/* Link and launch probe for the actual SDL/TTF sources, not LenoMusic. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_ttf/SDL_ttf.h>
int main(int argc,char **argv) {
    (void)argc; (void)argv;
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"1");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) return 1;
    if (!TTF_Init()) { SDL_Quit(); return 2; }
    SDL_Window *window=NULL;
    SDL_Renderer *renderer=NULL;
    if (!SDL_CreateWindowAndRenderer("Leno SDL link probe",390,700,SDL_WINDOW_HIGH_PIXEL_DENSITY,&window,&renderer)) {
        TTF_Quit(); SDL_Quit(); return 3;
    }
    bool running=true;
    while(running) {
        SDL_Event ev;
        while(SDL_PollEvent(&ev)) if(ev.type==SDL_EVENT_QUIT) running=false;
        SDL_SetRenderDrawColor(renderer,20,24,35,255);
        SDL_RenderClear(renderer);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
