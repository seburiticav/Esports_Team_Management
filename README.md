# Esports Manager

Aplicación de escritorio desarrollada en **C++17** y **Qt 6** para administrar
equipos de esports, jugadores, contratos, scrims y cuentas de *League of
Legends*. Los datos se almacenan localmente en archivos CSV y la integración con
la API de Riot Games y Data Dragon permite sincronizar cuentas, rangos,
maestrías, estadísticas de partidas e imágenes de campeones.

<img width="520" height="520" alt="app_icon" src="https://github.com/user-attachments/assets/4f972547-0607-40f1-b0c8-c27b0fa96059" />

## Integrantes

- Sebastian Buritica Velasco
- Andres Felipe Otero Barrera

## Funcionalidades

### Gestión del equipo y cuentas
- Interfaz de escritorio en tema oscuro con acentos dorados y azules inspirada
  en el cliente competitivo de *League of Legends*.
- CRUD completo de jugadores (consultar, agregar, editar y eliminar) con
  búsqueda exacta por cédula y autocompletado por nombre, apellido o cédula.
- Registro y asociación de cuentas de Riot Games (`Riot ID#Tagline`, `PUUID`,
  rango de SoloQ y winrate).
- Sincronización individual o masiva de cuentas, maestrías y partidas recientes
  desde la API de Riot Games.
- Administración de equipos y contratos activos/históricos.
- Cambio de rol de un jugador sincronizado con su contrato activo y sistema de
  **deshacer (Undo)** respaldado por un registro de auditoría en CSV.

### Datos de League of Legends e informes
- Descarga del catálogo e imágenes de campeones desde Data Dragon con vista
  previa integrada.
- Vista de **Maestrías** con filtrado de cuentas por campeón mediante matriz
  dispersa.
- **Jugadores registrados**: vista general del roster con rango, winrate, rol y
  equipo actual.
- **Bajo rendimiento**: informe ordenado por mayor número de muertes en partidas
  `CLASSIC` marcadas como `Requiere Revision`.
- **Agentes libres**: listado de jugadores sin contrato activo priorizados por
  winrate.
- **Últimas cinco partidas**: historial acotado de las 5 partidas más recientes
  por cuenta.
- **Comparador de jugadores**: comparación lado a lado de dos jugadores sobre
  sus últimas `N` partidas `CLASSIC` completas (duración ≥ 300 s), calculando
  victorias, winrate, K/D/A y KDA mediante un árbol de segmentos.
- **Winrate por parche**: análisis del winrate profesional de campeones por liga
  (`LCK`, `LEC`, `GLOBAL`, etc.) y parche, importando directamente el CSV de
  partidas profesionales de
  [Oracle's Elixir](https://oracleselixir.com/tools/downloads) o un CSV agregado
  (`region,patch,champion_name,winrate,games`).

### Scrims y drafts
- Registro manual de scrims con fecha, rival, parche, resultado, marcador,
  alineación opcional por rol (Top, Jungla, Mid, ADC, Support) y secuencia
  ordenada de picks y bans.
- Validación automática que impide repetir jugadores en la alineación o
  campeones dentro del draft.
- Incluye una scrim ficticia de demostración en `CSVs/state_scrims.csv` y
  `CSVs/state_scrim_draft.csv` que puede editarse o eliminarse.

> **Seguridad de la Riot API Key:** La clave se puede configurar desde el menú
> **Riot API** (permanece solo en memoria durante la sesión) o mediante la
> variable de entorno `RIOT_API_KEY`. No incluyas nunca tu clave en el código,
> README, CSV ni en el repositorio.

## Estructura del proyecto

```text
Esports_Team_Management/
├── CMakeLists.txt                     # Configuración de compilación y pruebas (CTest)
├── main.cpp                           # Punto de entrada de la aplicación Qt
├── mainwindow.h / .cpp / .ui          # Interfaz gráfica, lógica de vistas e integración Riot
├── app_resources.qrc / app_icon.rc    # Recursos embebidos (tema QSS e ícono)
├── src/
│   ├── data_structures.h              # Implementación propia de las 10 estructuras de datos
│   └── esports_core.h / .cpp          # Lectura/escritura CSV y agregación de Oracle's Elixir
├── tests/
│   ├── data_structures_tests.cpp      # Pruebas unitarias de las 10 estructuras de datos
│   └── oracle_elixir_import_tests.cpp # Pruebas de importación de CSV profesional
├── CSVs/                              # Persistencia local de entidades, auditoría y scrims
└── assets/                            # Tema QSS, emblemas de rango, logos y campeones
```

## Estructuras de datos

El proyecto implementa **10 estructuras de datos propias** en
[`src/data_structures.h`](src/data_structures.h) y las integra directamente en
las operaciones de la aplicación:

1. **Arreglo dinámico (`DynamicArray<T>`)**: arreglo contiguo con crecimiento
   geométrico (`capacidad × 2`, capacidad inicial 8). Sirve como base de
   almacenamiento para `Stack`, `PriorityQueue` y la tabla de ranuras de
   `HashTable`.
2. **Pila (`Stack<T>`)**: estructura LIFO construida sobre `DynamicArray<T>`.
   Mantiene `roleUndoStack` con los IDs de cambios de rol pendientes de
   deshacer; al iniciar la aplicación se reconstruye y valida en orden LIFO a
   partir de `CSVs/state_player_changes.csv`.
3. **Cola FIFO (`Queue<T>`)**: cola basada en lista simplemente enlazada con
   punteros `head_` y `tail_`. Coordina el procesamiento secuencial de
   peticiones asíncronas a la API de Riot tanto en `lolAccountUpdateQueue`
   (actualización de cuentas) como en `riotStatsQueue` (descarga de maestrías y
   partidas).
4. **Cola circular (`CircularQueue<T>`)**: búfer circular de capacidad fija
   (`k = 5`) con aritmética modular que sobrescribe automáticamente el registro
   más antiguo al llenarse. Conserva únicamente las cinco partidas más recientes
   de la cuenta seleccionada.
5. **Cola de prioridad (`PriorityQueue<T, Compare>`)**: montículo binario
   (*binary heap*) sobre `DynamicArray<T>` con comparador parametrizable.
   Ordena el informe de **Bajo rendimiento** (por mayor número de muertes) y el
   de **Agentes libres** (por mayor winrate), preservando el orden de entrada
   ante empates mediante un contador secuencial.
6. **Tabla hash (`HashTable<Key, Value, Hash, KeyEqual>`)**: tabla con
   direccionamiento abierto, sondeo cuadrático (`(start + probe²) % capacity`),
   capacidad siempre prima (`nextPrime`, inicial 17), factor de carga máximo ≤
   0.5 y marcadores de borrado (*tombstones*). Indexa jugadores por cédula
   (`playerIndicesById`) para búsqueda exacta directa y resuelve nombres de
   jugadores en la vista de Scrims.
7. **Conjunto hash (`HashSet<Value, Hash, ValueEqual>`)**: conjunto de elementos
   únicos implementado sobre `HashTable<Value, bool>`. En el registro de scrims
   garantiza que no haya jugadores repetidos en la alineación ni campeones
   duplicados entre picks y bans.
8. **Trie (`Trie`)**: árbol de prefijos con hijos almacenados en
   `std::map<unsigned char, std::unique_ptr<Node>>`. Indexa nombre completo,
   nombre, apellido y cédula normalizados para ofrecer hasta 12 sugerencias de
   autocompletado ordenadas lexicográficamente en el buscador de jugadores.
9. **Matriz dispersa (`SparseMatrix<T>`)**: estructura tipo *Dictionary of Keys*
   respaldada por `std::map<std::pair<int, int>, T>` que almacena únicamente
   entradas no nulas. Indexa los puntos de maestría por `(cuenta, campeón)` y
   permite filtrar cuentas por campeón (`rowsInColumn`) sin asignar una matriz
   densa.
10. **Árbol de segmentos (`SegmentTree<T, Combine>`)**: árbol de segmentos
    iterativo (*bottom-up*) sobre `std::vector<T>` con capacidad potencia de 2.
    Responde consultas de rango `[begin, end)` para acumular kills, deaths,
    assists, victorias y partidas jugadas en el **Comparador de jugadores**.

Las estructuras procesan, indexan y presentan los datos en memoria; los archivos
CSV siguen siendo el medio de persistencia. Adicionalmente, la capa de núcleo y
la interfaz Qt se apoyan en contenedores estándar (`QVector`, `QHash`, `QSet`,
`std::vector`, `std::map`) para carga de tablas y agregación de CSV.

## Complejidad algorítmica

Sea:
- `n`: número de elementos almacenados en la estructura.
- `k`: capacidad fija de la cola circular (`k = 5` en la aplicación).
- `m`: longitud de la clave o prefijo en el `Trie`, y `V` el número de nodos
  visitados en el subárbol del prefijo hasta recolectar `limit` resultados.
- `E`: número de entradas no nulas en `SparseMatrix` (para `R` cuentas y `C`
  campeones, con `E ≪ R · C`).

Se asume que copiar un elemento, evaluar el hash y comparar claves o prioridades
cuestan `O(1)`.

| Estructura | Operación | Tiempo (promedio / amortizado) | Tiempo (peor caso) | Espacio |
|---|---|---:|---:|---:|
| `DynamicArray` | Acceso por índice (`operator[]`) | `O(1)` | `O(1)` | `O(1)` aux. |
| `DynamicArray` | `pushBack` | `O(1)` amortizado | `O(n)` al redimensionar | `O(n)` total |
| `DynamicArray` | `removeAt(i)` | `O(n)` (`O(1)` al final) | `O(n)` | `O(1)` aux. |
| `Stack` | `push` | `O(1)` amortizado | `O(n)` al redimensionar | `O(n)` total |
| `Stack` | `pop`, `top`, `clear` | `O(1)` | `O(1)` | `O(1)` aux. |
| `Queue` enlazada | `enqueue`, `dequeue`, `front` | `O(1)` | `O(1)` | `O(n)` total |
| `Queue` enlazada | `clear` | `O(n)` | `O(n)` | `O(1)` aux. |
| `CircularQueue` | `enqueue`, `at`, consultas | `O(1)` | `O(1)` | `O(k)` (`O(1)` con `k = 5`) |
| `PriorityQueue` | `push` | `O(log n)` amortizado | `O(n)` si crece el arreglo | `O(n)` total |
| `PriorityQueue` | `pop` | `O(log n)` | `O(log n)` | `O(1)` aux. |
| `HashTable` / `HashSet` | `find`, `contains`, `erase` | `O(1)` | `O(n)` (colisiones) | `O(n)` total |
| `HashTable` / `HashSet` | `insert` | `O(1)` amortizado | `O(n)` (`O(n²)` en `rehash` degenerado) | `O(n)` total |
| `Trie` | `insert`, `containsPrefix` | `O(m)` (`O(m log Σ)`, `Σ ≤ 256`) | `O(m)` | `O(n · L)` total |
| `Trie` | `complete(prefix, limit)` | `O(m + V)` | `O(m + S)` (subárbol completo) | `O(limit)` salida |
| `SparseMatrix` | `set`, `get` | `O(log E)` | `O(log E)` | `O(E)` total |
| `SparseMatrix` | `rowsInColumn` | `O(E)` | `O(E)` | `O(r)` salida |
| `SegmentTree` | Construcción | `O(n)` | `O(n)` | `O(n)` (`< 4n` nodos) |
| `SegmentTree` | `query(begin, end)` | `O(log n)` | `O(log n)` | `O(1)` aux. |

**Notas de complejidad aplicada en la interfaz:**
- En los informes de **Bajo rendimiento** y **Agentes libres**, insertar `n`
  registros en `PriorityQueue` y extraerlos ordenados cuesta `O(n log n)`.
- En **Últimas cinco partidas**, cada inserción en `CircularQueue(5)` cuesta
  `O(1)` y mantiene siempre memoria acotada a `k = 5` elementos (tras ordenar
  las `p` partidas de la cuenta en `O(p log p)`).
- En el **Comparador de jugadores**, ordenar las `p` partidas del jugador cuesta
  `O(p log p)`, construir el `SegmentTree` cuesta `O(p)` y cada consulta de
  rango sobre las últimas `N` partidas cuesta `O(log p)`.
- En **Maestrías**, `SparseMatrix` evita una tabla densa de `O(R · C)` usando
  solo `O(E)` memoria; el filtro por campeón (`rowsInColumn`) recorre las `E`
  entradas activas en `O(E)`.
- Estas cotas describen las estructuras en memoria y no incluyen la lectura/escritura
  de archivos CSV en disco ni la latencia de red hacia la API de Riot Games.

## Tecnologías y requisitos

- **C++17**.
- **Qt 6** (módulos `Widgets`, `Network` y `Core`; compatible con Qt 5 en `CMakeLists.txt`).
- **CMake 3.16** o posterior.
- Compilador C++ compatible (MinGW o MSVC).
- Clave válida de Riot API para sincronización en línea.
- Conexión a Internet para consultar Riot Games y descargar recursos de Data Dragon.

## Instalación y ejecución

### Ejecutable portable de Windows

Extrae el paquete ZIP completo en una carpeta y ejecuta `Proyecto_EDD.exe`. No
muevas el ejecutable fuera de esa carpeta, ya que requiere las bibliotecas de
Qt, la carpeta `CSVs/` y los recursos incluidos.

### Compilar desde el repositorio

Abre `CMakeLists.txt` en Qt Creator, selecciona un kit de escritorio con Qt 6 y
compila el proyecto, o hazlo desde una terminal indicando `CMAKE_PREFIX_PATH`
con la ruta de instalación de Qt:

```powershell
git clone https://github.com/seburiticav/Esports_Team_Management.git
cd Esports_Team_Management
cmake -S . -B build -DCMAKE_PREFIX_PATH="<ruta-a-Qt>"
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

### Pruebas automatizadas

El proyecto incluye dos suites registradas en CTest:
- `data_structures_tests`: verifica las 10 estructuras de datos propias
  (`DynamicArray`, `Stack`, `Queue`, `PriorityQueue`, `CircularQueue`,
  `HashTable` con colisiones y `rehash`, `HashSet`, `SparseMatrix`,
  `SegmentTree` y `Trie`).
- `oracle_elixir_import_tests`: valida la importación, filtrado de filas de
  equipo y agregación global/por liga de CSV profesionales de Oracle's Elixir.

## Archivos de datos

Los CSV en `CSVs/` persisten jugadores (`state_players.csv`), cuentas de LoL
(`state_lol_users.csv`), equipos (`state_teams.csv`), contratos
(`state_contracts.csv`), catálogo de campeones (`state_champions.csv`),
maestrías (`state_masteries.csv`), partidas (`state_matches.csv`), estadísticas
(`state_stats.csv`), auditoría de cambios de rol (`state_player_changes.csv`),
scrims y drafts (`state_scrims.csv`, `state_scrim_draft.csv`), y estadísticas
profesionales por parche (`state_champion_patch_stats.csv`, generado al
importar). Haz una copia de seguridad antes de editarlos manualmente y no
publiques datos personales ni credenciales sin autorización.

## Uso de inteligencia artificial

75%~
