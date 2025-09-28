#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "SDL.h"


//SDL contaionr obj
typedef struct {
	SDL_Window *window;
	SDL_Renderer *renderer;
} sdl_t;

//emu config 
typedef struct {
	uint32_t window_width; //SDL window width
	uint32_t window_height; //SDL window height
	uint32_t fg_color;		//Foreground color RGBA8888
	uint32_t bg_color;		//Background color
	uint32_t scale_factor;  //Amount to scale a chip8 pixel by 20x 
} config_t;

//emu states
typedef enum {
	QUIT,
	RUNNING,
	PAUSED,
} emulator_state_t;

//CHIP 8 machine obj
typedef struct {
	emulator_state_t state;
} chip8_t;

bool init_sdl(sdl_t *sdl, const config_t config) {
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) !=0) {
		SDL_Log("SDL Subsystem Initialization Failed! %s\n", SDL_GetError());
		return false;
	}

	sdl->window = SDL_CreateWindow(
		"Chip-8 Emu",  
		SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED,
		config.window_width * config.scale_factor, 
		config.window_height * config.scale_factor, 
		0
	);

	if (!sdl->window) {
		SDL_Log("Could not create SDL window %s\n", SDL_GetError());
		return false;
	}

	sdl->renderer = SDL_CreateRenderer(sdl->window, -1, SDL_RENDERER_ACCELERATED);
	if (!sdl->renderer) {
		SDL_Log("Could not create SDL renderer %s\n", SDL_GetError());
		return false;
	}

	return true; //Success
}

//Set up initial emu config from passed arg
bool set_config_from_args(config_t *config, const int argc, char **argv) {	
	//set default
	*config = (config_t){
		.window_width = 64, // CHIP-8 Org X resolutuon
		.window_height = 32, // Org Y resolution
		.fg_color = 0xFFFFFFFF,	//White
		.bg_color = 0x00000000,	//Black
		.scale_factor = 20 		//Default resoulation will be 1280x640

	};
	
	//override
	for (int i = 1; i < argc; i++) 
		(void)argv[i]; //prevent compiler error from unused var argc/argv
	//....
	return true;
}

//Init CHIP8 Mach
bool init_chip8(chip8_t *chip8) {
	chip8->state = RUNNING; // Default machine state to on/running
	return true; //success
}

//Last stage cleanup
void final_cleanup(const sdl_t *sdl){
	SDL_DestroyRenderer(sdl->renderer);
	SDL_DestroyWindow(sdl->window);
	SDL_Quit(); //shutdown SDL subsystem 
}

//CLear screan/ SDL window to bg color
void clear_screen(sdl_t *sdl, const config_t config) {
	const uint8_t r = (config.bg_color >> 24) & 0xFF;
	const uint8_t g = (config.bg_color >> 16) & 0xFF;
	const uint8_t b = (config.bg_color >> 8) & 0xFF;
	const uint8_t a = (config.bg_color >> 0) & 0xFF;

	SDL_SetRenderDrawColor(sdl->renderer, r, g, b, a);
	SDL_RenderClear(sdl->renderer);
}

//update window with anychanges
void update_screen(sdl_t *sdl) {
	SDL_RenderPresent(sdl->renderer); 
}

//handle User input 
void handle_input(chip8_t *chip8) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                chip8->state = QUIT;
                break;
            case SDL_KEYDOWN:
                if (event.key.keysym.sym == SDLK_ESCAPE) {
                    chip8->state = QUIT; // quit on ESC
                }
                break;
        }
    }
}

//main?? hola idk
int main(int argc, char **argv) {

	//Initial Emulator config
	config_t config = {0};
	if (!set_config_from_args(&config, argc, argv)) exit(EXIT_FAILURE);

	//Initial SDL
	sdl_t sdl = {0 };
	if (!init_sdl(&sdl, config)) exit(EXIT_FAILURE); 

	//Initialize CHIP8 Machine
	chip8_t chip8 = {0};
	if (!init_chip8(&chip8)) exit(EXIT_FAILURE);

	//Initial Screen clear to background color
	clear_screen(&sdl, config);
	

	//main emu loop
	 while (chip8.state != QUIT) {
        handle_input(&chip8);
        // TODO: emulate chip8 cycle here

        SDL_Delay(16); // ~60 FPS
        update_screen(&sdl);
    }

	//Final cleanup
	final_cleanup(&sdl);

	exit(EXIT_SUCCESS);
}
