#pragma once

#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>

class GameObject;
class Geometria;
class Texture;

// Mallas y texturas ya cargadas, por ruta. Se reutilizan al cargar o al deshacer.
struct SceneResourceCache {
    std::unordered_map<std::string, std::shared_ptr<Geometria>> geometries;
    std::unordered_map<std::string, std::shared_ptr<Texture>> textures;
};

//No se guarda ningún dato propio
namespace SceneSerializer {
    //alias,es útil para escribir un parámetro largo en una forma más facil de llamarlo
    //Cada vez que llamamos SceneList, es igual si poner su forma de escriptura original
    using SceneList = std::vector<std::shared_ptr<GameObject>>;

    //path->la ruta del fichero de la escena y la escena que la va a guardar.
    bool SaveToFile(const std::string& path, const SceneList& scene);

    //Leer una verción que havia guardado anteriormente (Clave para implementar la funcion CTRL+Z)
    bool LoadFromFile(const std::string& path, SceneList& outScene, SceneResourceCache& cache);
    std::shared_ptr<GameObject> FindByUID(const SceneList& scene, uint32_t uid);

    //Convertir la ecena a un texto de memoria ó leer un texto de memória y convertirla en escena
    std::string ToString(const SceneList& scene);
    bool FromString(const std::string& text, SceneList& outScene, SceneResourceCache& cache);

    // Mete en la caché las mallas y texturas que ya usa la escena
    void CollectResources(const SceneList& scene, SceneResourceCache& cache);
}

