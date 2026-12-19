# Motor de Videojuego en C++

## a. Descripción del Motor y Enlaces

Este proyecto consiste en un **motor de videojuegos minimalista en C++** diseñado desde cero, utilizando CMake como sistema de construcción y librerías modernas para la gestión de ventanas, renderizado gráfico y gestión de recursos (como texturas y modelos 3D).

* **Enlace al repositorio de GitHub:** [github.com/Bole05/Motor-Videojoc](https://github.com/Bole05/Motor-Videojoc)

### Integrantes del Grupo
* **Bole Wu** - [GitHub del Integrante](https://github.com/Bole05)
* **Yangfeng Xu** - [GitHub del Integrante](https://github.com/yangfeng-xu)

### Librerías utilizadas
SDL3 (ventana e input), OpenGL 4.6 + glad (render), Dear ImGui (interfaz), Assimp (modelos 3D), DevIL (texturas), glm (matemáticas) y fmt.

* **Añadida en la Entrega 2:** nlohmann-json (escenas y ficheros `.meta`).

---

## b. Cómo Usar el Motor y Controles

### Requisitos previos
* Compilador compatible con C++17 o superior.
* CMake (versión 3.15 o superior).
* Gestor de paquetes `vcpkg` (utilizado para la gestión de dependencias configurado en el proyecto).

### Compilar
```
cmake -S . -B build
cmake --build build
```
El código fuente está en la carpeta `src/` y los recursos (modelos, texturas y shaders) en `assets/`.

### Ejecutar la release
1. Descarga el `.zip` de la última versión desde la página de [Releases](https://github.com/Bole05/Motor-Videojoc/releases).
2. Descomprímelo en cualquier carpeta.
3. Ejecuta `Motor.exe`. La carpeta `assets/` tiene que estar al lado del ejecutable.

La primera vez que se abre, el motor crea la carpeta `Library/` junto al ejecutable e importa todo lo que hay en `assets/` (puede tardar unos segundos).

### Controles de cámara
* **Clic Derecho (Mantener) + WASD:** Movimiento tipo FPS (First Person Shooter) libre por el espacio tridimensional.
* **Clic Derecho (Mantener) + Movimiento de Ratón:** *Free look around* (rotación de la vista de la cámara).
* **Rueda del Ratón:** Realiza zoom in/out sobre la escena.
* **ALT + Clic Izquierdo (Mantener) + Arrastrar:** Orbita la cámara alrededor del objeto seleccionado.
* **Tecla "F":** Realiza *focus* automático de la cámara hacia la geometría actualmente seleccionada.
* **SHIFT (Mantener):** Duplica la velocidad de movimiento de la cámara mientras se combina con los controles de desplazamiento.
* **Clic Central (Mantener) + Arrastrar:** Desplaza la cámara lateralmente (*pan*).

La velocidad y la sensibilidad de la cámara se pueden ajustar en el panel **Configuración → Input**.

#### Cámara como componente
* Nuevo componente **Cámara** (`GameObject → Crear Cámara` o `Inspector → Añadir componente → Cámara`).
* Opciones: FOV vertical, plano cercano, plano lejano y **Frustum culling**.

#### Frustum Culling
* Las mallas que quedan fuera del frustum de la cámara de juego activa **no se dibujan**.
* El frustum se puede ver en la escena con **Debug → Frustum de las cámaras**.
* La leyenda del Modo Debug indica con qué cámara se hace el culling y cuántas mallas se han descartado.

#### Octree
* Las cajas (AABB) de las mallas se guardan en un **octree** (máximo 4 objetos por nodo y 6 niveles de profundidad).
* Se usa para acelerar tanto el **frustum culling** como la **selección con el ratón**.
* **Debug → Octree** dibuja sus nodos.

### Selección y edición
* **Clic Izquierdo** sobre un modelo en la escena: selecciona la pieza que hay bajo el ratón (por ejemplo, la chimenea de la casa). La pieza seleccionada se resalta en naranja y su nombre aparece en la parte superior de la pantalla.
* **CTRL + Clic Izquierdo:** selecciona el modelo entero.
* **Clic Izquierdo en una zona vacía:** quita la selección.
* **Supr:** elimina el objeto seleccionado. **CTRL + D:** lo duplica.
* **F1:** activa o desactiva el **Modo Debug**.
* **CTRL + Z (nuevo):** deshacer. **CTRL + Y** o **CTRL + SHIFT + Z:** rehacer.

#### Selección con rayo (mouse picking)
* El **Clic Izquierdo** lanza un **rayo** desde la cámara y usa el **octree** para descartar objetos rápidamente.
* **Debug → Rayo de selección** dibuja el último rayo lanzado.

#### Deshacer / Rehacer
* **Edit → Deshacer / Rehacer** (CTRL + Z / CTRL + Y): historial de hasta 50 pasos basado en copias de la escena, que también recuerda qué objeto estaba seleccionado.

### Gestión de Modelos y Texturas (Drag & Drop)
* **Carga automática inicial:** Al arrancar el programa, el modelo por defecto `Baker_house` se cargará automáticamente en la escena.
* **Carga de modelos FBX:** El motor acepta *Drag & Drop* de ficheros en formato `.fbx` (con canal difuso de textura) desde cualquier ubicación de tu disco directamente a la aplicación. También acepta `.obj`.
* **Aplicación de texturas:** Puedes arrastrar ficheros de texturas (`.dds` o `.png`) mediante *Drag & Drop* para aplicarlos automáticamente a los `GameObjects` que se encuentren seleccionados en ese momento. Si se sueltan encima de la miniatura de un material en el Inspector, sustituyen solo esa textura.
* **Normales:** se importan del fichero. Si el modelo no las trae, Assimp las calcula. El Inspector indica de dónde vienen.
* **Escena inicial (nuevo):** en esta versión, la escena que se carga al arrancar es `assets/Street/Street environment.fbx`.
* **Modelos de fuera de `assets/` (nuevo):** al arrastrarlos, el motor los copia a `assets/` (junto con sus texturas) y los importa.

#### Resource Manager y carpeta `Library/`
* Todo lo que hay en `assets/` se **importa a un formato propio** dentro de `Library/`:
  * Mallas → `Library/Meshes/<UID>.mesh` (formato binario propio, una por submalla).
  * Modelos → `Library/Models/<UID>.model` (jerarquía de nodos con el UID de malla y textura de cada uno).
  * Texturas → `Library/Textures/<UID>.dds`.
* Cada asset tiene al lado un fichero **`.meta`** (JSON) con su **UID**, su tipo, la fecha de modificación del original, los UIDs de sus submallas y las **opciones de importado**.
* Al arrancar, el motor **escanea `assets/`**: si un asset ya está importado y no ha cambiado, solo lo registra; si es nuevo o ha cambiado (o falta su fichero en `Library/`), lo vuelve a importar manteniendo los mismos UIDs.
* Los recursos se piden por UID y tienen **contador de referencias**: se cargan en memoria (y en la GPU) con el primer uso y se liberan cuando nadie los usa.
* La escena ya no llama a Assimp directamente: los `GameObjects` usan recursos de `Library/` por UID.

#### Opciones de importado
Se abren haciendo **clic** en un asset del panel de Assets:
* Texturas: filtrado (nearest, linear, mipmaps), wrapping (repeat, clamp, mirror), flip X / flip Y.
* Modelos: escala global, ejes (Y arriba o Z arriba → Y arriba), ignorar cámaras e ignorar luces.
* Botón **Aplicar y reimportar**. Las opciones se guardan en el `.meta`.

### Ventanas del Editor e Interfaz
El editor está compuesto por diferentes paneles interactivos que se pueden mostrar u ocultar desde el menú superior **View**:
* **Escena:** Renderiza el espacio de trabajo con los modelos 3D cargados.
* **Consola:** Muestra el registro (*LOG*) detallado del proceso de carga de geometría (ASSIMP), texturas (DevIL), inicialización de librerías y posibles errores. Los avisos salen en amarillo y los errores en rojo, y se pueden filtrar.
* **Configuración:** Panel con gráficos de FPS, configuración de variables de los módulos (renderer, window, input, texturas) e información de hardware, memoria y versiones de software (SDL3, OpenGL, DevIL).
* **Jerarquía:** Lista desplegable con todos los `GameObjects` activos en la escena para su selección. Permite crear `GameObjects` vacíos y arrastrar unos objetos dentro de otros para organizar la jerarquía.
* **Inspector:** Muestra y detalla los componentes del objeto seleccionado (*Transform*, *Mesh* y *Textura*), incluyendo opciones avanzadas como visualizar normales o alternar la textura de comprobación (cuadrados blancos y negros).
* **Editor de Shaders:** Permite editar el código GLSL del vertex y del fragment shader y recompilarlo en directo, además de elegir el modo de sombreado (Blinn-Phong, normales, toon, sin luz, UVs).
* **Assets (nuevo):** contenido de la carpeta `assets/` (ver más abajo).

#### Panel de Assets
* Muestra el contenido de `assets/` por carpetas, con las submallas de cada modelo y si están importados o no (`[sin importar]`).
* El tooltip de cada recurso muestra su UID y cuántas referencias tiene.
* **Doble clic** en un modelo: se añade a la escena.
* **Clic** en un asset: abre sus **Opciones de importado** (ver *Gestión de Modelos y Texturas*).
* **Clic derecho → Borrar asset:** borra el original, su `.meta` y sus ficheros de `Library/` (solo si no se está usando en la escena).
* Se pueden arrastrar texturas del panel de Assets al selector de
