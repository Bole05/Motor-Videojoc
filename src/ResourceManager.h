#pragma once

#include <memory>
#include <unordered_map>
#include <string>
#include "Resource.h"


// Dueño de todos los recursos del motor. Los demás los piden por UID, nunca los copian.
class ResourceManager {
public:
    // Crea las carpetas de Library/ si no existen (llamar al arrancar)
    void Init() const;

    // Carpeta del ejecutable, terminada en '/' (ah¨ª est¨¢n assets/ y Library/)
    static std::string GetBaseDir();
    // Ruta del fichero en Library/ que corresponde a un recurso
    static std::string GenLibraryPath(Resource::Type type, UID uid);

    // Crea un recurso vacío del tipo indicado (uid = 0 -> genera uno nuevo)
    Resource* CreateNewResource(Resource::Type type, UID uid = 0);

    // Pide un recurso para usarlo: lo carga si hace falta y suma 1 al contador
    Resource* RequestResource(UID uid);

    // Deja de usar un recurso: resta 1 al contador (si llega a 0 se libera)
    void ReleaseResource(UID uid);

    // Consulta un recurso sin cargarlo ni tocar el contador (para el Inspector, por ejemplo)
    Resource* GetResource(UID uid) const;

    // Libera todos los recursos (llamar antes de destruir el contexto de OpenGL)
    void CleanUp() { resources.clear(); }
private:
    UID GenerateUID();

    std::unordered_map<UID, std::unique_ptr<Resource>> resources;
};