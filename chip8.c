#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "SDL.h"

typedef struct {
	SDL_Window *window;
} sdl_t;

typedef struct {
	uint32_t window_width; //SDL window width
	uint32_t window_height; //SDL window height
} config_t;

bool init_sdl(sdl_t *sdl, const config_t config) {
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) !=0) {
		SDL_Log("SDL Subsystem Initialization Failed! %s\n", SDL_GetError());
		return false;
	}

	sdl->window = SDL_CreateWindow(
		"Chip-8 Emu",  
		SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED,
		config.window_width, 
		config.window_height, 
		0
	);

	if (!sdl->window) {
		SDL_Log("Could not create SDL window %s\n", SDL_GetError());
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
	};
	
	//override
	for (int i = 1; i < argc; i++) 
		(void)argv[i]; //prevent compiler error from unused var argc/argv
	//....
	return true;
}

//Last stage cleanup
void final_cleanup(const sdl_t *sdl){
	SDL_DestroyWindow(sdl->window);
	SDL_Quit(); //shutdown SDL subsystem 
}

//main?? hola idk
int main(int argc, char **argv) {

	//Initial Emulator config
	config_t config = {0};
	if (!set_config_from_args(&config, argc, argv)) exit(EXIT_FAILURE);

	//Initial SDL
	sdl_t sdl = {0};
	if (!init_sdl(&sdl, config)) exit(EXIT_FAILURE); 

	//Final cleanup
	final_cleanup(&sdl);

	exit(EXIT_SUCCESS);
}
