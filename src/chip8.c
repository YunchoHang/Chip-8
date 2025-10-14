#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include "SDL.h"

// SDL container
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    uint32_t window_width;
    uint32_t window_height;
} sdl_t;

// CHIP-8 state
typedef struct {
    uint8_t memory[4096];
    uint8_t V[16];
    uint16_t I;
    uint16_t pc;
    uint16_t stack[16];
    uint8_t sp;
    uint8_t delay_timer;
    uint8_t sound_timer;
    uint8_t keypad[16];
    uint8_t gfx[64 * 32];
} chip8_t;

// CHIP-8 fontset
uint8_t chip8_fontset[80] = {
    0xF0,0x90,0x90,0x90,0xF0, // 0
    0x20,0x60,0x20,0x20,0x70, // 1
    0xF0,0x10,0xF0,0x80,0xF0, // 2
    0xF0,0x10,0xF0,0x10,0xF0, // 3
    0x90,0x90,0xF0,0x10,0x10, // 4
    0xF0,0x80,0xF0,0x10,0xF0, // 5
    0xF0,0x80,0xF0,0x90,0xF0, // 6
    0xF0,0x10,0x20,0x40,0x40, // 7
    0xF0,0x90,0xF0,0x90,0xF0, // 8
    0xF0,0x90,0xF0,0x10,0xF0, // 9
    0xF0,0x90,0xF0,0x90,0x90, // A
    0xE0,0x90,0xE0,0x90,0xE0, // B
    0xF0,0x80,0x80,0x80,0xF0, // C
    0xE0,0x90,0x90,0x90,0xE0, // D
    0xF0,0x80,0xF0,0x80,0xF0, // E
    0xF0,0x80,0xF0,0x80,0x80  // F
};

// Initialize CHIP-8
void chip8_init(chip8_t *chip8) {
    memset(chip8, 0, sizeof(chip8_t));
    chip8->pc = 0x200; // start of most ROMs
    memcpy(chip8->memory, chip8_fontset, 80);
}

// Load ROM
bool chip8_load_rom(chip8_t *chip8, const char *filename) {
    FILE *f = fopen(filename, "rb");
    if (!f) return false;
    fread(chip8->memory + 0x200, 1, 4096 - 0x200, f);
    fclose(f);
    return true;
}

// Key mapping (QWERTY)
uint8_t keymap[16] = {
    SDL_SCANCODE_X, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3,
    SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_A,
    SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_Z, SDL_SCANCODE_C,
    SDL_SCANCODE_4, SDL_SCANCODE_R, SDL_SCANCODE_F, SDL_SCANCODE_V
};

// Emulate one instruction
void emulate_instruction(chip8_t *chip8) {
    uint16_t opcode = (chip8->memory[chip8->pc] << 8) | chip8->memory[chip8->pc + 1];
    uint16_t nnn = opcode & 0x0FFF;
    uint8_t  nn  = opcode & 0x00FF;
    uint8_t  n   = opcode & 0x000F;
    uint8_t  x   = (opcode & 0x0F00) >> 8;
    uint8_t  y   = (opcode & 0x00F0) >> 4;

    chip8->pc += 2;

    switch (opcode & 0xF000) {
        case 0x0000:
            if (opcode == 0x00E0) memset(chip8->gfx, 0, sizeof(chip8->gfx));
            else if (opcode == 0x00EE) chip8->pc = chip8->stack[--chip8->sp];
            break;
        case 0x1000: chip8->pc = nnn; break;
        case 0x2000: chip8->stack[chip8->sp++] = chip8->pc; chip8->pc = nnn; break;
        case 0x3000: if (chip8->V[x] == nn) chip8->pc += 2; break;
        case 0x4000: if (chip8->V[x] != nn) chip8->pc += 2; break;
        case 0x5000: if (chip8->V[x] == chip8->V[y]) chip8->pc += 2; break;
        case 0x6000: chip8->V[x] = nn; break;
        case 0x7000: chip8->V[x] += nn; break;
        case 0x8000:
            switch (n) {
                case 0x0: chip8->V[x] = chip8->V[y]; break;
                case 0x1: chip8->V[x] |= chip8->V[y]; break;
                case 0x2: chip8->V[x] &= chip8->V[y]; break;
                case 0x3: chip8->V[x] ^= chip8->V[y]; break;
                case 0x4: {
                    uint16_t sum = chip8->V[x] + chip8->V[y];
                    chip8->V[0xF] = sum > 255;
                    chip8->V[x] = sum & 0xFF;
                    break;
                }
                case 0x5: chip8->V[0xF] = chip8->V[x] > chip8->V[y]; chip8->V[x] -= chip8->V[y]; break;
                case 0x6: chip8->V[0xF] = chip8->V[x] & 1; chip8->V[x] >>= 1; break;
                case 0x7: chip8->V[0xF] = chip8->V[y] > chip8->V[x]; chip8->V[x] = chip8->V[y] - chip8->V[x]; break;
                case 0xE: chip8->V[0xF] = (chip8->V[x] & 0x80) >> 7; chip8->V[x] <<= 1; break;
            }
            break;
        case 0x9000: if (chip8->V[x] != chip8->V[y]) chip8->pc += 2; break;
        case 0xA000: chip8->I = nnn; break;
        case 0xB000: chip8->pc = nnn + chip8->V[0]; break;
        case 0xC000: chip8->V[x] = (rand() % 256) & nn; break;
        case 0xD000: {
            uint8_t vx = chip8->V[x] % 64, vy = chip8->V[y] % 32;
            chip8->V[0xF] = 0;
            for (int row = 0; row < n; row++) {
                uint8_t sprite = chip8->memory[chip8->I + row];
                for (int col = 0; col < 8; col++) {
                    if ((sprite & (0x80 >> col)) != 0) {
                        int idx = (vx + col + ((vy + row) * 64)) % (64 * 32);
                        if (chip8->gfx[idx]) chip8->V[0xF] = 1;
                        chip8->gfx[idx] ^= 1;
                    }
                }
            }
            break;
        }
        case 0xE000:
            if (nn == 0x9E) { if (chip8->keypad[chip8->V[x]]) chip8->pc += 2; }
            else if (nn == 0xA1) { if (!chip8->keypad[chip8->V[x]]) chip8->pc += 2; }
            break;
        case 0xF000:
            switch (nn) {
                case 0x07: chip8->V[x] = chip8->delay_timer; break;
                case 0x0A: { // wait key
                    bool pressed = false;
                    for (int i = 0; i < 16; i++) {
                        if (chip8->keypad[i]) { chip8->V[x] = i; pressed = true; break; }
                    }
                    if (!pressed) chip8->pc -= 2; // repeat next cycle
                    break;
                }
                case 0x15: chip8->delay_timer = chip8->V[x]; break;
                case 0x18: chip8->sound_timer = chip8->V[x]; break;
                case 0x1E: chip8->I += chip8->V[x]; break;
                case 0x29: chip8->I = chip8->V[x] * 5; break;
                case 0x33: chip8->memory[chip8->I] = chip8->V[x] / 100;
                           chip8->memory[chip8->I + 1] = (chip8->V[x] / 10) % 10;
                           chip8->memory[chip8->I + 2] = chip8->V[x] % 10;
                           break;
                case 0x55: for (int i = 0; i <= x; i++) chip8->memory[chip8->I + i] = chip8->V[i]; break;
                case 0x65: for (int i = 0; i <= x; i++) chip8->V[i] = chip8->memory[chip8->I + i]; break;
            }
            break;
    }
}

// Update timers at 60Hz
void update_timers(chip8_t *chip8) {
    if (chip8->delay_timer > 0) chip8->delay_timer--;
    if (chip8->sound_timer > 0) {
        chip8->sound_timer--;
        // optional: beep
    }
}

// Render
void render_chip8(sdl_t *sdl, chip8_t *chip8) {
    SDL_SetRenderDrawColor(sdl->renderer, 0, 0, 0, 255);
    SDL_RenderClear(sdl->renderer);

    SDL_SetRenderDrawColor(sdl->renderer, 255, 255, 255, 255);
    int scale_x = sdl->window_width / 64;
    int scale_y = sdl->window_height / 32;
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 64; x++) {
            if (chip8->gfx[x + y * 64]) {
                SDL_Rect rect = { x * scale_x, y * scale_y, scale_x, scale_y };
                SDL_RenderFillRect(sdl->renderer, &rect);
            }
        }
    }
    SDL_RenderPresent(sdl->renderer);
}

// Poll keypad
void poll_keys(chip8_t *chip8) {
    const uint8_t *state = SDL_GetKeyboardState(NULL);
    for (int i = 0; i < 16; i++) chip8->keypad[i] = state[keymap[i]];
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("Usage: %s rom\n", argv[0]); return 0; }

    srand(time(NULL));

    chip8_t chip8;
    chip8_init(&chip8);
    if (!chip8_load_rom(&chip8, argv[1])) { printf("Failed to load ROM\n"); return 1; }

    sdl_t sdl = {0};
    sdl.window_width = 640;
    sdl.window_height = 320;

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER);
    sdl.window = SDL_CreateWindow("CHIP-8 Emulator", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, sdl.window_width, sdl.window_height, 0);
    sdl.renderer = SDL_CreateRenderer(sdl.window, -1, SDL_RENDERER_ACCELERATED);

    bool quit = false;
    uint32_t last_timer_update = SDL_GetTicks();

    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) quit = true;

        poll_keys(&chip8);
        emulate_instruction(&chip8);

        uint32_t now = SDL_GetTicks();
        if (now - last_timer_update >= 16) { // ~60Hz
            update_timers(&chip8);
            last_timer_update = now;
        }

        render_chip8(&sdl, &chip8);
        SDL_Delay(1); // small delay to reduce CPU usage
    }

    SDL_DestroyRenderer(sdl.renderer);
    SDL_DestroyWindow(sdl.window);
    SDL_Quit();

    return 0;
}
