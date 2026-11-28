# Esports Manager

Aplicación de escritorio desarrollada en C++ y Qt para administrar jugadores
de esports y sus cuentas de League of Legends. Los datos se guardan localmente
en archivos CSV; la integración con Riot permite actualizar cuentas, rangos,
maestrías y estadísticas de partidas.
de esports y sus cuentas de League of Legends. Los datos de la aplicación se
guardan localmente en archivos CSV; la integración con Riot Games permite
actualizar cuentas, rangos, maestrías y estadísticas de partidas.

<img width="520" height="520" alt="app_icon" src="https://github.com/user-attachments/assets/4f972547-0607-40f1-b0c8-c27b0fa96059" />

## Integrantes

- Sebastian Buritica Velasco
- Andres Felipe Otero Barrera

## Funcionalidades

- Interfaz de tema oscuro con acentos dorados y azules, inspirada en la estética
  competitiva de League of Legends.
- Consultar, agregar, editar y eliminar jugadores.
- Registrar cuentas de Riot y asociarlas a jugadores.
- Actualizar una o todas las cuentas desde Riot, incluyendo Riot ID, rango y
  winrate.
- Administrar equipos y contratos, y consultar jugadores registrados y agentes
  libres.
- Cambiar el rol de un jugador, actualizar el contrato activo y deshacer cambios
  usando la auditoría.
- Descargar maestrías, partidas recientes y estadísticas. La vista de maestrías
  muestra hasta las cinco maestrías con más puntos por cuenta y permite filtrar
  cuentas por campeón mediante una matriz dispersa.
- Consultar informes de rendimiento y las últimas cinco partidas.
- Comparar dos jugadores con sus últimas partidas CLASSIC guardadas y consultar
  su KDA en un rango configurable mediante un árbol de segmentos.
- Buscar jugadores por cédula y autocompletar nombres con una tabla hash y un
  trie.
- Filtrar partidas propias por parche y consultar el WR profesional de campeones
  por liga y parche. El informe agrega victorias y apariciones de partidas
  profesionales importadas y no depende de las partidas guardadas de las cuentas.
- Registrar scrims manualmente, con rival, alineación opcional, marcador y draft
  ordenado; el conjunto hash evita repetir un campeón entre picks y bans.
- Revisar una scrim ficticia de demostración en la pestaña **Scrims**; sus datos
  están marcados como ejemplo y se pueden quitar de los CSV de scrims.
- Descargar imágenes de campeones y verlas desde las tablas.

La clave de Riot se puede introducir desde el menú **Riot API**. Se mantiene
solo en memoria durante esa sesión; también se puede proporcionar mediante la
variable de entorno `RIOT_API_KEY`. No incluyas la clave en el código, README,
CSV ni repositorio.

## Estructuras de datos

El proyecto implementa estructuras propias en `src/data_structures.h` y las
usa en operaciones de la interfaz:

1. **Arreglo dinámico (`DynamicArray`)**: almacena elementos y sirve como base
   de la pila y del heap de la cola de prioridad.
2. **Pila (`Stack`)**: mantiene los IDs de cambios de rol pendientes de
   deshacer. Al iniciar, se reconstruye leyendo
   `CSVs/state_player_changes.csv`.
3. **Cola FIFO (`Queue`)**: procesa en orden las cuentas pendientes de
   sincronización con Riot.
4. **Cola de prioridad (`PriorityQueue`)**: ordena el informe de jugadores con
   bajo rendimiento por muertes y el de agentes libres por winrate. Conserva el
   orden de entrada cuando hay empates.
5. **Cola circular (`CircularQueue`)**: conserva las cinco partidas más
   recientes que se muestran para la cuenta seleccionada.
6. **Tabla hash (`HashTable`)**: indexa jugadores por cédula para búsqueda
   directa.
7. **Conjunto hash (`HashSet`)**: valida que los campeones no se repitan en el
   draft de una scrim.
8. **Trie (`Trie`)**: ofrece sugerencias de autocompletado para nombres y
   cédulas de jugadores.
9. **Matriz dispersa (`SparseMatrix`)**: indexa puntos de maestría por cuenta y
   campeón, y permite filtrar cuentas sin crear una matriz densa.
10. **Árbol de segmentos (`SegmentTree`)**: suma K/D/A y victorias sobre rangos
    de partidas para comparar KDA de jugadores.

Las estructuras procesan y presentan datos; los CSV siguen siendo el medio de
persistencia. Las scrims y las acciones ordenadas de sus drafts se guardan en
`CSVs/state_scrims.csv` y `CSVs/state_scrim_draft.csv`. Sus pruebas están en
`tests/data_structures_tests.cpp`.

El informe de campeones muestra el WR de partidas profesionales, calculado como
victorias del campeón divididas por sus apariciones en partidas de Oracle's
Elixir. Se puede importar el CSV original de partidas profesionales
([descargas oficiales](https://oracleselixir.com/tools/downloads)) o un CSV
agregado con el encabezado `region,patch,champion_name,winrate,games`. En el
CSV agregado, `region` representa la liga (o `GLOBAL` para todas las ligas);
las estadísticas se guardan en `CSVs/state_champion_patch_stats.csv`.

## Complejidad algorítmica

Sea `n` la cantidad de elementos almacenados y `k` la capacidad de la cola
circular. Se considera que copiar un elemento y comparar prioridades cuestan
`O(1)`.

| Estructura | Operación | Tiempo | Espacio |
|---|---|---:|---:|
| `DynamicArray` | Acceso por índice | `O(1)` | — |
| `DynamicArray` | `pushBack` | `O(1)` | `O(n)` |
| `DynamicArray` | `removeAt` | `O(n)`; quitar el último cuesta `O(1)` | — |
| `Stack` | `top`, `push` y `pop` | `O(1)` | `O(n)` |
| `Queue` enlazada | `front`, `enqueue` y `dequeue` | `O(1)` | `O(n)` |
| `Queue` enlazada | `clear` | `O(n)` | — |
| `CircularQueue` | `enqueue`, `at` y consultas de tamaño | `O(1)` | `O(k)` |
| `PriorityQueue` (heap binario) | `push` | `O(log n)`| `O(n)` |
| `PriorityQueue` (heap binario) | `pop` | `O(log n)` | — |
| `HashTable` y `HashSet` | Búsqueda, inserción y eliminación | `O(1)` promedio; `O(n)` peor caso | `O(n)` |
| `Trie` | Insertar o buscar prefijo de longitud `m` | `O(m)` | `O(n · m)` en función de las claves almacenadas |

En los informes, insertar los `n` registros en una cola de prioridad y
extraerlos para mostrarlos cuesta `O(n log n)` en total. La cola circular
mantiene un máximo de `k = 5` partidas y agregar cada una cuesta `O(1)`.
Estas cifras describen las operaciones de las estructuras, no la lectura de
CSV ni las solicitudes de red a Riot.

## Tecnologías y requisitos

- C++17.
- Qt 6 con los módulos Widgets y Network.
- CMake 3.16 o posterior.
- Un compilador C++ compatible, por ejemplo MinGW o MSVC.
- Una clave de Riot válida para las funciones que consultan la API.
- Conexión a Internet para consultar Riot y descargar recursos de Data Dragon.

## Instalación y ejecución

### Ejecutable portable de Windows

Extrae el paquete ZIP completo en una carpeta y ejecuta `Proyecto_EDD.exe`.
No muevas el ejecutable fuera de esa carpeta: necesita las bibliotecas de Qt,
los CSV y los recursos incluidos.

### Compilar desde el repositorio

Abre el `CMakeLists.txt` de la raíz del repositorio en Qt Creator, selecciona un
kit de Qt 6 para escritorio y configura el proyecto.

También puedes compilar desde una terminal. Configura `CMAKE_PREFIX_PATH` con la
carpeta de instalación de Qt:

```powershell
git clone --branch Sebastian-Buritica https://github.com/seburiticav/Esports_Team_Management.git
cd Esports_Team_Management
cmake -S . -B build -DCMAKE_PREFIX_PATH="<ruta-a-Qt>"
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## Archivos de datos

Los CSV de `CSVs/` contienen jugadores, cuentas, equipos, contratos, maestrías,
partidas, estadísticas y auditoría de roles. La aplicación los lee y actualiza
durante el uso. Haz una copia de seguridad antes de editarlos manualmente y no
publiques datos personales o de cuentas sin autorización.

## Uso de inteligencia artificial

75%~
