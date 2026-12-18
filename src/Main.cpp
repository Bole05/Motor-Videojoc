#include <SDL3/SDL_main.h>
#include "Engine.h"

int main(int argc, char* argv[]) {
    Engine engine;

    // Si Init o el bucle fallan, se limpia igual: cada módulo solo libera lo que llegó a crear
    int result = 0;
    if (!engine.Init()) {
        result = -1;
    }
    else if (!engine.Run()) {
        result = -1;
    }

    engine.CleanUp();
    return result;
}
