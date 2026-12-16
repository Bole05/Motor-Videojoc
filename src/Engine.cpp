#include "Engine.h"
#include "ResourceTexture.h"
#include "ResourceMesh.h"
#include <glad/glad.h>
#include <fmt/core.h>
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
    
    // ---- PRUEBA FASE 3 (borrar después) ----
    {
        ResourceManager& rm = renderer.resources;

        // 1. Textura: PNG -> DDS -> cargar el DDS
        Resource* t = rm.CreateNewResource(Resource::Type::Texture);
        const std::string png = ResourceManager::GetBaseDir() + "assets/Lenna.png";
        if (ResourceTexture::ImportToLibrary(png, t->GetLibraryFile())) {
            auto* rt = static_cast<ResourceTexture*>(rm.RequestResource(t->GetUID()));
            if (rt) LOG("Prueba DDS: %s (%dx%d)", t->GetLibraryFile().c_str(),
                rt->GetTexture().GetWidth(), rt->GetTexture().GetHeight());
            rm.ReleaseResource(t->GetUID());
        }

        // 2. Malla: un cuadrado -> .mesh -> borrar de RAM -> volver a leer el .mesh
        auto* m = static_cast<ResourceMesh*>(rm.CreateNewResource(Resource::Type::Mesh));
        m->vertices = { 0,0,0,  1,0,0,  1,1,0,  0,1,0 };   // 4 vértices
        m->indices = { 0,1,2,  0,2,3 };                   // 2 triángulos
        m->ComputeAABB();
        m->SaveToFile(m->GetLibraryFile());

        m->vertices.clear();   // ahora la malla solo existe en el fichero
        m->indices.clear();

        rm.RequestResource(m->GetUID());   // LoadInMemory -> LoadFromFile
        LOG("Prueba MESH: %s -> %u vertices, %u indices", m->GetLibraryFile().c_str(),
            m->GetVertexCount(), m->GetIndexCount());
        rm.ReleaseResource(m->GetUID());
    }   
    return true;
}

// ─────────────────────────────────────────────
//  Run: bucle principal
// ─────────────────────────────────────────────

void Engine::Run() {
    isRunning = true;
    while (isRunning) {
        const Uint64 frameStart = SDL_GetTicksNS();

        ProcessInput();
        Update();
        Render();

        // Límite de FPS (panel Configuración). 0 = sin límite.
        const int limit = renderer.GetFpsLimit();
        if (limit > 0) {
            const Uint64 target = 1000000000ull / (Uint64)limit;
            const Uint64 elapsed = SDL_GetTicksNS() - frameStart;
            if (elapsed < target) SDL_DelayNS(target - elapsed);
        }
    }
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
            if (!editor.WantCaptureMouse()) {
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
                        renderer.PickAt(event.button.x, event.button.y,
                                        (float)window.GetWidth(), (float)window.GetHeight(), wholeModel);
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
            if (!editor.WantCaptureMouse()) {
                renderer.OnMouseWheel(event.wheel.y);
            }
        }
        else if (event.type == SDL_EVENT_KEY_DOWN) {
            if (!editor.WantTextInput()) {
                const bool ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0;
                const bool shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;

                if (event.key.key == SDLK_DELETE) {
                    renderer.DeleteSelected();
                    editor.MarkSceneChanged();          // nuevo
                }
                else if (event.key.key == SDLK_D && ctrl) {
                    renderer.DuplicateSelected();
                    editor.MarkSceneChanged();          // nuevo
                }
                else if (event.key.key == SDLK_Z && ctrl) {   // nuevo
                    if (shift) editor.Redo();           // Ctrl+Shift+Z = rehacer
                    else       editor.Undo();           // Ctrl+Z = deshacer
                }
                else if (event.key.key == SDLK_Y && ctrl) {   // nuevo
                    editor.Redo();                      // Ctrl+Y = rehacer
                }
                else if (event.key.key == SDLK_F && !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) {
                    renderer.FocusSelected();           // esto ya lo tenías
                }
            }
        }
    }
}

// ─────────────────────────────────────────────
//  Update / Render
// ─────────────────────────────────────────────

void Engine::Update() {
    Uint64 now = SDL_GetTicks();
    float deltaTime = (lastTime > 0) ? static_cast<float>(now - lastTime) / 1000.0f : 0.016f;
    lastTime = now;

    editor.RecordFrameTime(deltaTime);
    renderer.Update(deltaTime, !editor.WantTextInput());
}

void Engine::Render() {
    editor.BeginFrame();
    editor.Draw(window);       // paneles de la interfaz
    renderer.Render(window);   // escena 3D
    editor.EndFrame();         // la interfaz se dibuja encima de la escena
    window.SwapBuffers();
}

// ─────────────────────────────────────────────
//  CleanUp: recursos y ventana
// ─────────────────────────────────────────────

void Engine::CleanUp() {
    editor.CleanUp();
    renderer.CleanUp();
    window.CleanUp();
    LOG("Motor apagado correctamente.");
}
