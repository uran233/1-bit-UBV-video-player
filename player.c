#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

extern void process_frame_asm(void* pixel_data, void* texture_buffer, int width, int height);

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uzycie: %s nazwa_filmu.ubv\n", argv[0]);
        return 1;
    }

    FILE* file = fopen(argv[1], "rb");
    if (!file) {
        printf("Blad: Nie moge otworzyc pliku!\n");
        return 1;
    }

    uint8_t ubv_header[32];
    if (fread(ubv_header, 1, 32, file) < 32) {
        printf("Blad: Plik naglowkowy jest uszkodzony!\n");
        fclose(file);
        return 1;
    }

    uint16_t width      = *(uint16_t*)&ubv_header[4];
    uint16_t height     = *(uint16_t*)&ubv_header[6];
    uint16_t fps        = *(uint16_t*)&ubv_header[8];
    uint32_t num_frames = *(uint32_t*)&ubv_header[10];
    uint32_t raw_size   = *(uint32_t*)&ubv_header[14];

    if (fps == 0) fps = 25;

    printf("Format UBV: %dx%d, %d FPS, Klatek: %u, Rozmiar klatki: %u bajtow\n",
           width, height, fps, num_frames, raw_size);

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("SDL Init Error: %s\n", SDL_GetError());
        fclose(file);
        return 1;
    }

    SDL_Surface* screen = SDL_SetVideoMode((int)width, (int)height, 32, SDL_SWSURFACE);
    if (!screen) {
        printf("SDL_SetVideoMode Error: %s\n", SDL_GetError());
        SDL_Quit();
        fclose(file);
        return 1;
    }
    SDL_WM_SetCaption("Uranko Bitmap Video Player", NULL);

    uint8_t* frame_full = (uint8_t*)malloc(raw_size);
    if (!frame_full) {
        printf("Blad: Brak pamieci!\n");
        fclose(file);
        SDL_Quit();
        return 1;
    }

    int running = 1;
    int paused = 0;
    int finished = 0;
    SDL_Event event;
    uint32_t frame_count = 0;

    uint32_t step_frames = 5u * (uint32_t)fps;
    uint32_t delay_ms = 1000u / (uint32_t)fps;

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            }
            else if (event.type == SDL_KEYDOWN) {
                switch (event.key.keysym.sym) {
                    case SDLK_SPACE:
                        if (!finished) {
                            paused = !paused;
                            if (paused) {
                                SDL_WM_SetCaption("Uranko Bitmap Video Player [PAUZA]", NULL);
                            } else {
                                SDL_WM_SetCaption("Uranko Bitmap Video Player", NULL);
                            }
                        }
                        break;

                    case SDLK_RIGHT:
                        if (num_frames > 0) {
                            frame_count += step_frames;
                            if (frame_count >= num_frames) {
                                frame_count = num_frames - 1;
                            }
                            fseek(file, 32L + (long)frame_count * (long)raw_size, SEEK_SET);
                            finished = 0;
                            if (!paused) {
                                SDL_WM_SetCaption("Uranko Bitmap Video Player", NULL);
                            }
                        }
                        break;

                    case SDLK_LEFT:
                        if (num_frames > 0) {
                            if (frame_count > step_frames) {
                                frame_count -= step_frames;
                            } else {
                                frame_count = 0;
                            }
                            fseek(file, 32L + (long)frame_count * (long)raw_size, SEEK_SET);
                            finished = 0;
                            if (!paused) {
                                SDL_WM_SetCaption("Uranko Bitmap Video Player", NULL);
                            }
                        }
                        break;

                    default:
                        break;
                }
            }
        }

        if (finished || frame_count >= num_frames) {
            finished = 1;
            SDL_WM_SetCaption("Uranko Bitmap Video Player [KONIEC]", NULL);
            SDL_Delay(33);
            continue;
        }

        if (!paused) {
            size_t read = fread(frame_full, 1, raw_size, file);
            if (read < raw_size) {
                finished = 1;
                continue;
            }

            if (SDL_MUSTLOCK(screen)) {
                if (SDL_LockSurface(screen) < 0) {
                    SDL_Delay(delay_ms);
                    continue;
                }
            }

            process_frame_asm(frame_full, screen->pixels, (int)width, (int)height);

            if (SDL_MUSTLOCK(screen)) {
                SDL_UnlockSurface(screen);
            }

            SDL_Flip(screen);
            frame_count++;
        }

        SDL_Delay(delay_ms);
    }

    printf("Odtwarzacz zamkniety.\n");
    free(frame_full);
    fclose(file);
    SDL_Quit();
    return 0;
}
