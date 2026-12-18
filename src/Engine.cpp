#include "Engine.h"
#include "ResourceTexture.h"
#include "ResourceModel.h"
#include "ResourceMesh.h"
#include <glad/glad.h>
#include <fmt/core.h>
#include <exception>
#include "Log.h"

// ─────────────────────────────────────────────
//  Constructor / Destructor
// ─────────────────────────────────────────────

Engine::Engine() : isRunning(false), lastTime(0) {}

Engine::~Engine() {
    CleanUp();
}

// ─────────────────────────────────────────────
//  Init: ventana → GLAD → estado OpenGL → Renderer (con ImGui)
// ─────────────────────────────────────────────

bool Engine::Init() {
    started = true;

    // 1. Crear ventana y contexto OpenGL
    if (!window.Init("Motor 3D - Model Viewer & Editor", 1280, 720, true, false)) {
        return false;
    }

    // Habilitar eventos de drag & drop
    SDL_SetEventEnabled(SDL_EVENT_DROP_FILE, true);

    // 2. Inicializar GLAD (carga los punteros de función de OpenGL desde el driver)
    if (gladLoadGLLoader(reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress)) == 0) {
        LOG("Error al cargar la libreria GLAD");
        return false;
    }

    // Información de la GPU
    LOG("GLAD cargado. Vendor: %s", (const char*)glGetString(GL_VENDOR));
    LOG("GPU: %s", (const char*)glGetString(GL_RENDERER));
    LOG("OpenGL version: %s", (const char*)glGetString(GL_VERSION));
    LOG("GLSL: %s", (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION));

    // 3. Estado global de OpenGL
    glViewport(0, 0, window.GetWidth(), window.GetHeight());
    glEnable(GL_DEPTH_TEST);

    // 4. Inicializar el motor (Renderer: shaders, cámara, modelo inicial)
    if (!renderer.Init()) {
        return false;
    }

    // 5. Inicializar el editor (Dear ImGui)
    if (!editor.Init(window)) {
        return false;
    }

    lastTime = SDL_GetTicks();

    return true;
}

// ─────────────────────────────────────────────
//  Run: bucle principal
// ─────────────────────────────────────────────

bool Engine::Run() {
    isRunning = true;
    bool ok = true;
    while (isRunning) {
        const Uint64 frameStart = SDL_GetTicksNS();

        try {
            ProcessInput();
            if (!Update() || !Render()) {
                LOG("Error en el frame: se para el motor.");
                ok = false;
                break;
            }
        }
        catch (const std::exception& e) {
            LOG("Excepcion en el bucle principal: %s", e.what());
            ok = false;
            break;
        }

        // Límite de FPS (panel Configuración). 0 = sin límite.
        const int limit = renderer.GetFpsLimit();
        if (limit > 0) {
            const Uint64 target = 1000000000ull / (Uint64)limit;
            const Uint64 elapsed = SDL_GetTicksNS() - frameStart;
            if (elapsed < target) SDL_DelayNS(target - elapsed);
        }
    }
    isRunning = false;
    return ok;
}

// ─────────────────────────────────────────────
//  ProcessInput: eventos SDL, ImGui, ratón y teclado
// ─────────────────────────────────────────────

void Engine::ProcessInput() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        // Enviar eventos al editor (Dear ImGui)
        editor.ProcessEvent(event);

        if (event.type == SDL_EVENT_QUIT) {
            isRunning = false;
            LOG("Cerrando el motor...");
        }
        else if (event.type == SDL_EVENT_WINDOW_RESIZED) {
            unsigned int w = event.window.data1;
            unsigned int h = event.window.data2;
            window.SetSize(w, h);
            glViewport(0, 0, w, h);
        }
        else if (event.type == SDL_EVENT_DROP_BEGIN) {
            editor.OnFileDragBegin();
        }
        else if (event.type == SDL_EVENT_DROP_POSITION) {
            // Posición del ratón mientras se arrastra un fichero sobre la ventana
            editor.OnFileDragMove(event.drop.x, event.drop.y);
        }
        else if (event.type == SDL_EVENT_DROP_COMPLETE) {
            editor.OnFileDragEnd();
        }
        else if (event.type == SDL_EVENT_DROP_FILE) {
            std::string path = event.drop.data;
            LOG("Fichero arrastrado: %s (en %.0f, %.0f)", path.c_str(), event.drop.x, event.drop.y);
            // Se pasa también el punto donde se ha soltado (para sustituir texturas del Inspector)
            editor.HandleDroppedFile(path, event.drop.x, event.drop.y);
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            // Solo si el ratón está sobre la imagen de la ventana "Escena"
            if (editor.IsSceneHovered()) {
                const SDL_Keymod mod = SDL_GetModState();
                if (event.button.button == SDL_BUTTON_RIGHT) {
                    // Clic derecho (mantener): mirar alrededor + moverse con WASD
                    renderer.BeginFreeLook();
                    SDL_SetWindowRelativeMouseMode(window.GetWindow(), true);   // ocultar y fijar el cursor
                }
                else if (event.button.button == SDL_BUTTON_MIDDLE) {
                    renderer.BeginPan();
                }
                else if (event.button.button == SDL_BUTTON_LEFT) {
                    if (mod & SDL_KMOD_ALT) {
                        // ALT + clic izquierdo (mantener) + arrastrar: orbitar alrededor del objeto seleccionado
                        renderer.BeginOrbit();
                    } else {
                        // Clic izquierdo = seleccionar la pieza bajo el ratón (con CTRL, el modelo entero)
                        const bool wholeModel = (mod & SDL_KMOD_CTRL) != 0;
                        const glm::vec2 pos = editor.GetScenePos();
                        const glm::vec2 size = editor.GetSceneSize();
                        renderer.PickAt(event.button.x - pos.x, event.button.y - pos.y, size.x, size.y, wholeModel);
                    }
                }
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            if (event.button.button == SDL_BUTTON_RIGHT && renderer.IsFreeLookActive()) {
                renderer.EndFreeLook();
                SDL_SetWindowRelativeMouseMode(window.GetWindow(), false);
            }
            else if (event.button.button == SDL_BUTTON_LEFT) {
                renderer.EndOrbit();
            }
            else if (event.button.button == SDL_BUTTON_MIDDLE) {
                renderer.EndPan();
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            if (renderer.IsFreeLookActive()) {
                renderer.FreeLook(event.motion.xrel, event.motion.yrel);
            }
            else if (renderer.IsOrbitActive()) {
                renderer.Orbit(event.motion.xrel, event.motion.yrel);
            }
            else if (renderer.IsPanActive()) {
                renderer.Pan(event.motion.xrel, event.motion.yrel);
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            if (editor.IsSceneHovered()) {
                renderer.OnMouseWheel(event.wheel.y);
            }
        }
        else if (event.type == SDL_EVENT_KEY_DOWN) {
            if (!editor.WantTextInput()) {
                const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
                const bool shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;

                if (event.key.key == SDLK_DELETE) {
                    renderer.DeleteSelected();
                    editor.MarkSceneChanged();
                }
                else if (event.key.key == SDLK_D && ctrl) {
                    renderer.DuplicateSelected();
                    editor.MarkSceneChanged();
                }
                else if (event.key.key == SDLK_Z && ctrl) {
                    if (shift) editor.Redo();           // Ctrl+Shift+Z = rehacer
                    else       editor.Undo();           // Ctrl+Z = deshacer
                }
                else if (event.key.key == SDLK_Y && ctrl) {
                    editor.Redo();                      // Ctrl+Y = rehacer
                }
                else if (event.key.key == SDLK_F && !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) {
                    renderer.FocusSelected();
                }
            }
        }
    }
}

// ─────────────────────────────────────────────
//  Update / Render
// ─────────────────────────────────────────────

bool Engine::Update() {
    Uint64 now = SDL_GetTicks();
    float deltaTime = (lastTime > 0) ? static_cast<float>(now - lastTime) / 1000.0f : 0.016f;
    lastTime = now;

    editor.RecordFrameTime(deltaTime);
    renderer.Update(deltaTime, !editor.WantTextInput());
    return true;
}

bool Engine::Render() {
    editor.BeginFrame();
    editor.Draw(window);       // paneles (la ventana "Escena" fija el tamaño del framebuffer)
    renderer.Render();         // escena 3D en su framebuffer

    // Fondo de la ventana principal, debajo de la interfaz
    glViewport(0, 0, window.GetWidth(), window.GetHeight());
    glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    editor.EndFrame();
    window.SwapBuffers();
    return true;
}

// ─────────────────────────────────────────────
//  CleanUp: recursos y ventana
// ─────────────────────────────────────────────

void Engine::CleanUp() {
    if (!started) return;
    started = false;

    // Orden inverso a Init: el editor y el renderer liberan GPU antes de destruir el contexto
    editor.CleanUp();
    renderer.CleanUp();
    window.CleanUp();
    LOG("Motor apagado correctamente.");
}
