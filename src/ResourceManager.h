#pragma once

#include <memory>
#include <unordered_map>
#include "Resource.h"

// Dueño de todos los recursos del motor. Los demás los piden por UID, nunca los copian.
class ResourceManager {
public:
    // Crea un recurso vacío del tipo indicado (uid = 0 -> genera uno nuevo)
    Resource* CreateNewResource(Resource::Type type, UID uid = 0);

    // Pide un recurso para usarlo: lo carga si hace falta y suma 1 al contador
    Resource* RequestResource(UID uid);

    // Deja de usar un recurso: resta 1 al contador (si llega a 0 se libera)
    void ReleaseResource(UID uid);

    // Consulta un recurso sin cargarlo ni tocar el contador (para el Inspector, por ejemplo)
    Resource* GetResource(UID uid) const;

private:
    UID GenerateUID();

    std::unordered_map<UID, std::unique_ptr<Resource>> resources;
};