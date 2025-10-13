#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include "SDL.h"

// SDL container
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
} sdl_t;

// emulator config
typedef struct {
    uint32_t window_width;
    uint32_t window_height;
    uint32_t fg_color;
    uint32_t bg_color;
    uint32_t scale_factor;
} config_t;

// emulator states
typedef enum {
    QUIT,
    RUNNING,
    PAUSED
} emulator_state_t;

// CHIP-8 machine
typedef struct {
    emulator_state_t state;
    uint8_t memory[4096];
    uint8_t V[16];
    uint16_t I;
    uint16_t pc;
    uint16_t stack[16];
    uint8_t sp;
    uint8_t delay_timer;
    uint8_t sound_timer;
    uint8_t keypad[16];
    uint8_t display[64 * 32];
} chip8_t;

// Key mapping for CHIP-8 keypad
const SDL_Keycode keymap[16] = {
    SDLK_x, SDLK_1, SDLK_2, SDLK_3, // 0 1 2 3
    SDLK_q, SDLK_w, SDLK_e, SDLK_a, // 4 5 6 7
    SDLK_s, SDLK_d, SDLK_z, SDLK_c, // 8 9 A B
    SDLK_4, SDLK_r, SDLK_f, SDLK_v  // C D E F
};

bool init_sdl(sdl_t *sdl, const config_t config) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        SDL_Log("SDL Init Failed: %s\n", SDL_GetError());
        return false;
    }
    sdl->window = SDL_CreateWindow(
        "CHIP-8 Emulator",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        config.window_width * config.scale_factor,
        config.window_height * config.scale_factor, 0
    );
    if (!sdl->window) { SDL_Log("Failed to create window: %s\n", SDL_GetError()); return false; }

    sdl->renderer = SDL_CreateRenderer(sdl->window, -1, SDL_RENDERER_ACCELERATED);
    if (!sdl->renderer) { SDL_Log("Failed to create renderer: %s\n", SDL_GetError()); return false; }

    return true;
}

bool set_config_from_args(config_t *config, const int argc, char **argv) {
    (void)argc; (void)argv;
    *config = (config_t){
        .window_width = 64,
        .window_height = 32,
        .fg_color = 0xFFFFFFFF,
        .bg_color = 0x000000FF,
        .scale_factor = 20
    };
    return true;
}

bool init_chip8(chip8_t *chip8) {
    memset(chip8, 0, sizeof(*chip8));
    static const uint8_t fontset[80] = {
        0xF0,0x90,0x90,0x90,0xF0, 0x20,0x60,0x20,0x20,0x70,
        0xF0,0x10,0xF0,0x80,0xF0, 0xF0,0x10,0xF0,0x10,0xF0,
        0x90,0x90,0xF0,0x10,0x10, 0xF0,0x80,0xF0,0x10,0xF0,
        0xF0,0x80,0xF0,0x90,0xF0, 0xF0,0x10,0x20,0x40,0x40,
        0xF0,0x90,0xF0,0x90,0xF0, 0xF0,0x90,0xF0,0x10,0xF0,
        0xF0,0x90,0xF0,0x90,0x90, 0xE0,0x90,0xE0,0x90,0xE0,
        0xF0,0x80,0x80,0x80,0xF0, 0xE0,0x90,0x90,0x90,0xE0,
        0xF0,0x80,0xF0,0x80,0xF0, 0xF0,0x80,0xF0,0x80,0x80
    };
    memcpy(&chip8->memory[0x50], fontset, sizeof(fontset));
    chip8->pc = 0x200;
    chip8->state = RUNNING;
    srand((unsigned)time(NULL));
    return true;
}

bool load_rom(chip8_t *chip8, const char *filename) {
    FILE *rom = fopen(filename, "rb");
    if (!rom) { perror("Failed to open ROM"); return false; }
    size_t bytes = fread(&chip8->memory[0x200], 1, sizeof(chip8->memory) - 0x200, rom);
    fclose(rom);
    if (bytes == 0) { fprintf(stderr,"Invalid ROM: %s\n",filename); return false; }
    printf("Loaded ROM: %s (%zu bytes)\n", filename, bytes);
    return true;
}

void final_cleanup(const sdl_t *sdl) {
    SDL_DestroyRenderer(sdl->renderer);
    SDL_DestroyWindow(sdl->window);
    SDL_Quit();
}

void clear_screen(sdl_t *sdl, const config_t config) {
    SDL_SetRenderDrawColor(
        sdl->renderer,
        (config.bg_color >> 24) & 0xFF,
        (config.bg_color >> 16) & 0xFF,
        (config.bg_color >> 8) & 0xFF,
        (config.bg_color >> 0) & 0xFF
    );
    SDL_RenderClear(sdl->renderer);
}

void render_display(sdl_t *sdl, const config_t config, const chip8_t *chip8) {
    clear_screen(sdl, config);
    for (int y=0;y<32;y++){
        for(int x=0;x<64;x++){
            uint8_t pixel = chip8->display[y*64+x];
            uint32_t color = pixel ? config.fg_color : config.bg_color;
            SDL_SetRenderDrawColor(
                sdl->renderer,
                (color >>24)&0xFF,(color>>16)&0xFF,(color>>8)&0xFF,(color>>0)&0xFF
            );
            SDL_Rect r = {x*config.scale_factor, y*config.scale_factor, config.scale_factor, config.scale_factor};
            SDL_RenderFillRect(sdl->renderer,&r);
        }
    }
    SDL_RenderPresent(sdl->renderer);
}

void handle_input(chip8_t *chip8) {
    SDL_Event event;
    while(SDL_PollEvent(&event)){
        if(event.type==SDL_QUIT) chip8->state=QUIT;
        else if(event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE) chip8->state=QUIT;

        // key press
        for(int i=0;i<16;i++){
            if(event.type==SDL_KEYDOWN && event.key.keysym.sym==keymap[i]) chip8->keypad[i]=1;
            if(event.type==SDL_KEYUP && event.key.keysym.sym==keymap[i]) chip8->keypad[i]=0;
        }
    }
}

void emulate_cycle(chip8_t *chip8){
    uint16_t opcode=(chip8->memory[chip8->pc]<<8)|chip8->memory[chip8->pc+1];
    chip8->pc+=2;

    switch(opcode & 0xF000){
        case 0x0000:
            if(opcode==0x00E0) memset(chip8->display,0,sizeof(chip8->display));
            else if(opcode==0x00EE) chip8->pc=chip8->stack[--chip8->sp];
            break;
        case 0x1000: chip8->pc=opcode&0x0FFF; break;
        case 0x2000: chip8->stack[chip8->sp++]=chip8->pc; chip8->pc=opcode&0x0FFF; break;
        case 0x3000: if(chip8->V[(opcode&0x0F00)>>8]==(opcode&0x00FF)) chip8->pc+=2; break;
        case 0x4000: if(chip8->V[(opcode&0x0F00)>>8]!=(opcode&0x00FF)) chip8->pc+=2; break;
        case 0x5000: if(chip8->V[(opcode&0x0F00)>>8]==chip8->V[(opcode&0x00F0)>>4]) chip8->pc+=2; break;
        case 0x6000: chip8->V[(opcode&0x0F00)>>8]=opcode&0x00FF; break;
        case 0x7000: chip8->V[(opcode&0x0F00)>>8]+=opcode&0x00FF; break;
        case 0x8000: {
            uint8_t x=(opcode&0x0F00)>>8,y=(opcode&0x00F0)>>4;
            switch(opcode&0x000F){
                case 0x0: chip8->V[x]=chip8->V[y]; break;
                case 0x1: chip8->V[x]|=chip8->V[y]; break;
                case 0x2: chip8->V[x]&=chip8->V[y]; break;
                case 0x3: chip8->V[x]^=chip8->V[y]; break;
                case 0x4:{
                    uint16_t sum=chip8->V[x]+chip8->V[y];
                    chip8->V[0xF]=sum>255;
                    chip8->V[x]=sum&0xFF;
                    break;
                }
                case 0x5: chip8->V[0xF]=chip8->V[x]>chip8->V[y]; chip8->V[x]-=chip8->V[y]; break;
                case 0x6: chip8->V[0xF]=chip8->V[x]&1; chip8->V[x]>>=1; break;
                case 0x7: chip8->V[0xF]=chip8->V[y]>chip8->V[x]; chip8->V[x]=chip8->V[y]-chip8->V[x]; break;
                case 0xE: chip8->V[0xF]=(chip8->V[x]&0x80)>>7; chip8->V[x]<<=1; break;
                default: printf("Unknown opcode: 0x%04X\n",opcode); break;
            }
            break;
        }
        case 0x9000: if(chip8->V[(opcode&0x0F00)>>8]!=chip8->V[(opcode&0x00F0)>>4]) chip8->pc+=2; break;
        case 0xA000: chip8->I=opcode&0x0FFF; break;
        case 0xB000: chip8->pc=(opcode&0x0FFF)+chip8->V[0]; break;
        case 0xC000: chip8->V[(opcode&0x0F00)>>8]=(rand()%256)&(opcode&0x00FF); break;
        case 0xD000:{
            uint8_t x=chip8->V[(opcode&0x0F00)>>8];
            uint8_t y=chip8->V[(opcode&0x00F0)>>4];
            uint8_t height=opcode&0x000F;
            chip8->V[0xF]=0;
            for(int row=0;row<height;row++){
                uint8_t sprite=chip8->memory[chip8->I+row];
                for(int col=0;col<8;col++){
                    if((sprite & (0x80>>col))){
                        int idx=((y+row)%32)*64+((x+col)%64);
                        if(chip8->display[idx]) chip8->V[0xF]=1;
                        chip8->display[idx]^=1;
                    }
                }
            }
            break;
        }
        case 0xE000:{
            uint8_t x=(opcode&0x0F00)>>8;
            switch(opcode&0x00FF){
                case 0x9E: if(chip8->keypad[x]) chip8->pc+=2; break;
                case 0xA1: if(!chip8->keypad[x]) chip8->pc+=2; break;
                default: printf("Unknown opcode: 0x%04X\n",opcode); break;
            }
            break;
        }
        case 0xF000:{
            uint8_t x=(opcode&0x0F00)>>8;
            switch(opcode&0x00FF){
                case 0x07: chip8->V[x]=chip8->delay_timer; break;
                case 0x0A:{
                    bool key_pressed=false;
                    for(int i=0;i<16;i++){
                        if(chip8->keypad[i]){
                            chip8->V[x]=i;
                            key_pressed=true;
                            break;
                        }
                    }
                    if(!key_pressed) chip8->pc-=2;
                    break;
                }
                case 0x15: chip8->delay_timer=chip8->V[x]; break;
                case 0x18: chip8->sound_timer=chip8->V[x]; break;
                case 0x1E: chip8->I+=chip8->V[x]; break;
                case 0x29: chip8->I=0x50+chip8->V[x]*5; break;
                case 0x33: chip8->memory[chip8->I]=chip8->V[x]/100;
                           chip8->memory[chip8->I+1]=(chip8->V[x]/10)%10;
                           chip8->memory[chip8->I+2]=chip8->V[x]%10;
                           break;
                case 0x55: for(int i=0;i<=x;i++) chip8->memory[chip8->I+i]=chip8->V[i]; break;
                case 0x65: for(int i=0;i<=x;i++) chip8->V[i]=chip8->memory[chip8->I+i]; break;
                default: printf("Unknown opcode: 0x%04X\n",opcode); break;
            }
            break;
        }
        default: printf("Unknown opcode: 0x%04X\n",opcode); break;
    }
}

int main(int argc,char **argv){
    config_t config;
    if(!set_config_from_args(&config,argc,argv)) exit(EXIT_FAILURE);

    sdl_t sdl;
    if(!init_sdl(&sdl,config)) exit(EXIT_FAILURE);

    chip8_t chip8;
    if(!init_chip8(&chip8)) exit(EXIT_FAILURE);

    if(argc<2){ printf("Usage: %s <rom_file>\n",argv[0]); exit(EXIT_FAILURE); }
    if(!load_rom(&chip8,argv[1])) exit(EXIT_FAILURE);

    uint32_t last_timer_tick=SDL_GetTicks();

    while(chip8.state!=QUIT){
        handle_input(&chip8);
        emulate_cycle(&chip8);
        render_display(&sdl,config,&chip8);

        uint32_t now=SDL_GetTicks();
        if(now-last_timer_tick>=1000/60){
            if(chip8.delay_timer>0) chip8.delay_timer--;
            if(chip8.sound_timer>0) chip8.sound_timer--;
            last_timer_tick=now;
        }
        SDL_Delay(1);
    }

    final_cleanup(&sdl);
    return 0;
}
