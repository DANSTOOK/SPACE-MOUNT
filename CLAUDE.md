# Space Mount — Reglas del proyecto

Acción-RPG en tercera persona, exploración del sistema solar, año 2035.
Motor: **Unreal Engine 5.9**. Proyecto: `PrototipAI.uproject`, módulo de juego: `SpaceMount`.

## Estado actual

**Fase 1 — Greybox / Sandbox de pruebas.** Solo funcionalidad core en `L_TestSandbox`.
No se escribe lógica narrativa, cinemáticas ni misiones de los 3 capítulos todavía.

| Bloque | Sistema | Estado |
|---|---|---|
| 1 | Inventario y loot | **Verificado en PIE, incluidos los casos limite** |
| 1b | Gravedad por cuerpo celeste | C++ **compilado**; falta crear `DA_Luna` y enchufarlo al GameMode |
| 1c | Cofres y barra rápida de 9 ranuras | **Verificado en PIE**, teclas 1-9 y rueda incluidas |
| 2 | Armas láser y daño | No empezado |
| 3 | Crafteo | No empezado |

## Decisión de arquitectura: componentes estándar, no GAS

Fase 1 usa **componentes C++ estándar**, no Gameplay Ability System. GAS aporta
replicación de atributos, predicción de cliente y efectos apilables — nada de eso
hace falta para un sandbox de un jugador, y su coste de arranque (ASC, AttributeSet,
GameplayEffects, GameplayCues) frena el greybox.

La reevaluación toca en el **Capítulo 2**, donde el *Proyecto Valkiria* mete poderes
psíquicos, escudos portátiles y módulos de sigilo: eso sí es territorio GAS.
Para que migrar no sea reescribir, se respetan estas costuras:

- El daño pasa **siempre** por `UHealthComponent`, nunca se toca la vida directamente.
- Los tipos de daño son `UDamageType` (clases), no un enum suelto.
- Nada de lógica de combate en los Blueprints de personaje: toda en componentes.

## Inventario: qué está verificado

El Bloque 1 está probado en PIE, no solo escrito. Lo comprobado con números:

| Caso | Resultado |
|---|---|
| Apilado | 3 + 5 de Helio-3 → **8 en una casilla**, no en dos |
| Tope de pila | **40 por casilla para todo el catalogo** (`MaxStack`) |
| Reparto por `MaxStack` | 128 de Helio-3 (tope 40) → casillas de **40 / 40 / 40 / 8** |
| Orden de llenado | Primero completa pilas a medias, luego abre casilla nueva |
| Peso | 128×0,5 + 6×1,2 + 1×3,0 = **74,2 kg** exactos |
| Inventario lleno | 24/24 casillas → `IsFull` cierto, `GetAcceptableAmount` = 0 |
| Recogida parcial | Hueco para 1 y montón de 2 → coge **1**, el pickup sobrevive con **1** |
| Sin hueco | Objeto que no cabe → coge **0** y el pickup no se destruye |
| Baja del objetivo | Al vaciarse la zona, el interactor queda sin objetivo (`EndPlay` limpia) |

**La UI no conoce el catálogo.** `WBP_InventoryTest` recorre `GetSlots()` y pinta una
fila por casilla ocupada, con el índice real. No tiene nombres de objeto escritos a
mano: si mañana aparece un ítem nuevo, sale solo. Un mismo objeto repartido en tres
casillas se ve como varias filas, que es lo que de verdad hay.

El aviso de interacción tampoco compone texto: el `APickupActorBase` ya devuelve
`"Recoger Helio-3 x3"` desde `GetInteractionPrompt`, y el widget solo le antepone la
tecla. Si cambia el nombre o la cantidad, el aviso cambia sin tocar la UI.

### Lo que el inventario todavía no hace

- No se puede tirar nada desde la UI. `DropSlot` existe en C++ y está sin usar.
- No hay mover ni intercambiar casillas, ni ordenar.
- No hay límite de peso: `GetTotalWeight` informa, pero nada lo usa para frenar.
- El widget es una lista de texto; no hay rejilla, iconos ni arrastrar.

## Controles del sandbox

| Tecla | Acción |
|---|---|
| **F** | Interactuar / recoger (`IA_Interact`) |
| **E** | Abrir y cerrar la mochila (`IA_Inventory`) |
| **1**–**9** | Elegir ranura de la barra rápida (`IA_HotbarSlot`) |
| **Rueda** | Pasar de ranura en ranura (`IA_HotbarCycle`) |
| WASD | Mover |
| Espacio | Saltar |

**Las teclas viven en `IMC_Default.DefaultKeyMappings`, no en `Mappings`.** En
UE 5.9 el `InputMappingContext` conserva un array `Mappings` heredado que el
editor ya no lee: escribir ahí no da error y no ata ninguna tecla. Esto costó
una ronda entera de pruebas con la barra sin responder.

Hasta ahora la tabla de arriba decía F y E pero el asset tenía **`IA_Interact`
en E** y **`IA_Inventory` sin tecla ninguna**: el menú no se podía abrir con el
teclado y el aviso "[F]" mentía. Ya está corregido y probado en PIE.

**Las nueve teclas comparten una sola acción.** `IA_HotbarSlot` es Axis1D y cada
dígito lleva un modificador `Scalar` con su número, así que el valor que llega
es 1..9 y el personaje solo resta uno. Nueve acciones separadas habrían sido
nueve assets y nueve eventos para lo mismo.

El aviso de recoger lleva la tecla **escrita a mano** en `WBP_InventoryTest`
(`"[F]   {P}"`), igual que el `[E] cerrar` del menú. Si se remapea una acción
hay que tocar esos dos textos; no se leen del `IMC_Default`.


## La mochila

- **40 casillas** (`NumSlots`), **40 por pila** (`MaxStack`) para el catálogo actual.
- Un recurso ocupa **una casilla por pila**: 128 de Helio-3 son 40/40/40/8, cuatro casillas.
- **`bUnique`**: objetos de los que solo cabe **uno en toda la mochila**, no uno por
  casilla. Es para armas y herramientas: se recoge una pistola láser, no cinco.
  `AddItem` y `GetAcceptableAmount` respetan la regla juntos, para que la recogida
  parcial del pickup y lo que el inventario acepta de verdad nunca se contradigan.

### La rejilla

`WBP_InventoryTest` pinta una **rejilla de 8 columnas** con una celda por casilla
real, ocupada o no: las vacías muestran su índice, las llenas nombre y cantidad.
Cada celda es un `WBP_InventorySlot` (un `Border` con un `TextBlock`) que se crea
en `RefrescarInventario` y sabe pintarse sola con su evento `Rellenar`. La UI
sigue sin conocer el catálogo: recorre `GetSlots()` y ya está.

**El toggle dispara con `Started`, no con `Triggered`.** `Triggered` se repite cada
fotograma mientras la tecla está bajada, así que el menú se abría y cerraba muchas
veces por pulsación y parecía que parpadeaba. `Started` salta una sola vez.

Al abrirse, el menú libera el ratón (`bShowMouseCursor` y
`SetInputMode_GameAndUIEx`) y al cerrarse lo devuelve al juego. Efecto lateral a
tener en cuenta: con el ratón libre el visor de PIE pierde el foco, así que el
comando `shot` captura el visor del editor en vez de la partida.

### Arrastrar y partir pilas

La casilla se arrastra con el botón izquierdo y se parte por la mitad con el
derecho. Las dos cosas viven en `WBP_InventorySlot`, no en el menú: la celda
sabe arrastrarse y sabe recibir, y el menú solo las coloca.

- **La carga útil del arrastre es la propia casilla de origen.** Al soltar, el
  destino lee su `MiIndice` y llama a `MoveSlot`. No se pasa el ítem ni la
  cantidad: el C++ ya decide si fusiona, intercambia o no toca nada.
- **El fantasma bajo el ratón es un clon de la casilla** rellenado con los
  mismos datos, así que se ve exactamente lo que se está moviendo.
- **El botón derecho parte la pila por la mitad** (`SplitSlot` con
  `Cantidad / 2`). Repetir baja 40-20-10-5-2-1, que da cualquier cantidad sin
  pedir un número por teclado.

Dos cosas que costaron encontrar y conviene no volver a pisar:

- **El `UserWidget` de la casilla tenía `SelfHitTestInvisible`.** Con eso sus
  eventos de ratón (`OnMouseButtonDown`, `OnDragDetected`, `OnDrop`) no se
  disparan nunca, aunque los hijos sí se vean. Tiene que ser `Visible`.
- **El pin `DragKey` de `DetectDragIfPressed` nace vacío.** En el editor el nodo
  aparece con el botón izquierdo puesto, pero creado por código llega sin tecla
  y el arrastre no arranca jamás. Hay que escribir `"LeftMouseButton"` a mano.

Verificado en PIE con arrastres de ratón de verdad, no llamando al C++:

| Caso | Resultado |
|---|---|
| Mover a casilla vacía | Helio-3 x24 de la casilla 0 a la 20 |
| Fusionar | 10 sobre 14 del mismo ítem → **24 en una casilla** |
| Intercambiar | Chatarra y regolito cambian de sitio |
| Partir con botón derecho | 24 → **12 y 12** |

### Tirar cosas

La papelera es **una casilla más de la misma rejilla**, con `EsDescarte` puesto,
en la fila de abajo. Al estar dentro de `SlotGrid`, el `ClearChildren` de cada
refresco se la lleva y se vuelve a crear: nunca salen dos.

**Nada se borra.** `DropSlotToWorld` vacía la casilla y genera un
`BP_Pickup_Base` a 160 cm por delante del dueño, con el ítem y la cantidad que
había, así que lo tirado se puede volver a recoger. Si falta `DropPickupClass`
o el actor no llega a generarse, **la casilla no se toca**: mejor quedarse con
el objeto que evaporarlo por un fallo al spawnear.

Soltar **fuera del menú** hace lo mismo, por `OnDragCancelled`. Es la misma
llamada, así que las dos formas de tirar no pueden divergir.

| Caso | Resultado |
|---|---|
| Arrastrar a TIRAR | Helio-3 x24 sale de la mochila, pickups **21 → 22** |
| Soltar fuera del panel | Chatarra x9 sale, pickups **22 → 23** |
| Volver a recogerlo | Vuelve a la mochila con F |

### Lo que falta en la mochila

- No hay iconos: las celdas son texto.
- No hay límite de peso: `GetTotalWeight` informa, pero nada lo usa para frenar.
- La rejilla se sale un poco por abajo del panel; es cosmético.

## Gravedad: una propiedad del cuerpo celeste, no del mapa

El juego salta entre Luna, Marte y Fobos, y la gravedad cambia el salto, el
jetpack, la caída, el alcance al lanzar objetos y lo que pesa cargar el
inventario. Por eso **no** se escribe a mano en el `WorldSettings` de cada mapa:
si vive ahí, cada nivel la repite, nadie puede consultarla en ejecución y el
jetpack no tiene de dónde leerla.

- `UCelestialBodyDataAsset` guarda el perfil: gravedad en **m/s²** (como se
  publica en las fichas reales), salto, control aéreo, frenado en caída.
- `ASpaceMountGameModeBase` lo traduce una vez al arrancar: escribe
  `WorldSettings->GlobalGravityZ` (cm/s², negativa) y aplica al peón el salto y
  el control aéreo. Dispara `OnCelestialBodyApplied`; nadie sondea en bucle.
- **`GravityScale` del `CharacterMovementComponent` se queda en 1.0.** La
  gravedad real ya está en `WorldSettings`; tocar las dos multiplicaría el
  efecto y haría el ajuste imposible de razonar.
- El salto **no** se deriva de la gravedad. Con menos gravedad el mismo impulso
  ya sube mucho más; cada cuerpo necesita su ajuste de tacto para seguir siendo
  jugable.

**Estado provisional (greybox).** `L_TestSandbox` lleva la gravedad lunar
escrita a mano en su `WorldSettings` (`GlobalGravityZ = -162`) y el salto
ajustado en el CDO del personaje, porque el C++ de arriba todavía no está
compilado. En cuanto lo esté, ese valor suelto se borra y el nivel pasa a
leerlo del `DA_Luna` a través del GameMode. No añadir más mapas con la
gravedad a mano.

| Cuerpo | m/s² | Fracción de g | Capítulo |
|---|---|---|---|
| Tierra | 9,81 | 1,00 | referencia |
| Luna | 1,62 | 0,166 | 1 — La Cara Oculta |
| Marte | 3,72 | 0,379 | 2 — Cenizas Rojas |
| Fobos | 0,0057 | 0,00058 | 3 — El Origen |

En Fobos la gravedad es tan baja que correr y saltar dejan de ser el modo de
moverse: el diseño del capítulo 3 debe tratar el suelo casi como vuelo libre, y
la velocidad de escape (~11 m/s) es alcanzable de un salto.

## División C++ / Blueprints

| C++ | Blueprints |
|---|---|
| Arquitectura core, GameMode, GameInstance, PlayerController | UI (widgets) |
| Structs, Enums, Data Assets, Data Tables | VFX y audio |
| Componentes de sistema (`UInventoryComponent`, `UHealthComponent`...) | Prototipado visual y composición de actores |
| Interfaces y delegados | Hooks de presentación (`BlueprintImplementableEvent`) |

## Reglas duras

1. **Prohibido `Tick` para lógica de inventario, daño o crafteo.** Todo dirigido por
   eventos: overlaps, delegados, input. Los componentes nacen con
   `PrimaryComponentTick.bCanEverTick = false`.
2. **Desacoplamiento por interfaz.** Pickups, repetidores, terminales y estaciones
   implementan `IInteractableInterface`. Nadie hace cast a clases concretas.
3. **La UI solo escucha.** Los widgets se suscriben a Dynamic Multicast Delegates
   (`OnInventoryUpdated`, `OnHealthChanged`, `OnItemCrafted`) y jamás consultan en bucle
   ni conocen al propietario del componente.
4. **`ItemID` es la clave canónica.** Recetas, objetivos de misión y guardado referencian
   `FName ItemID`, nunca rutas de asset ni punteros directos.
5. **La gravedad se lee del cuerpo celeste.** Nada de constantes de gravedad
   sueltas en Blueprints ni de `GravityScale` ajustado a ojo: el valor sale de
   `UCelestialBodyDataAsset` a través del GameMode.
6. **Soft refs para presentación.** Iconos y mallas van en `TSoftObjectPtr` para no
   cargar el catálogo entero al arrancar.

## Estructura de carpetas

```
Source/SpaceMount/
  Core/                     GameMode, GameInstance, PlayerController, interfaces base
                            CelestialBodyDataAsset (gravedad por planeta)
  Systems/Inventory/        Data Assets de ítems, UInventoryComponent, pickups
  Systems/Combat/           Armas láser, traces, UHealthComponent, tipos de daño
  Systems/Crafting/         Data Tables de recetas, UCraftingComponent, estaciones

Content/SpaceMount/
  Core/  Systems/  Characters/  Maps/  UI/
```

Mapas: `L_TestSandbox` (actual), `L_Moon_Ch1` (futuro).

## Convenciones de nombres

- C++: `UItemDataAsset`, `APickupActorBase`, `IInteractableInterface`, `FInventorySlot`, `EItemType`.
- Assets: `DA_` data assets, `DT_` data tables, `BP_` blueprints, `WBP_` widgets, `L_` niveles.
- Código y comentarios en inglés para identificadores; textos de cara al jugador en `FText` localizable.

## Entorno de compilación

Visual Studio 2022 Community con "Desarrollo de juegos con C++" está instalado
(MSVC 14.44, Windows SDK 10.0.26100). El módulo `SpaceMount` compila.

Compilar sin abrir Visual Studio, con el editor **cerrado**:

```
"C:/Users/defaultuser0/Epic Games/UE_5.9/Engine/Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe" \
  "C:/Users/defaultuser0/Epic Games/UE_5.9/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll" \
  SpaceMountEditor Win64 Development -Project="<ruta>/PrototipAI.uproject"
```

`Build.bat` falla desde Git Bash porque la ruta del motor lleva un espacio.
Con el editor abierto, Live Coding bloquea a UnrealBuildTool: hay que cerrarlo.
Una **clase C++ nueva** exige reiniciar el editor aunque la compilación use Live
Coding; los cambios dentro de clases que ya existen sí entran en caliente.

## Conexión MCP con el editor

UE 5.9 trae el plugin `ModelContextProtocol` de Epic. `.mcp.json` en la raíz
apunta a `http://127.0.0.1:8000/mcp`, y
`Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini` tiene
`bAutoStartServer=True`, así que el servidor vuelve solo tras cada reinicio.

## Arte 3D: Blender junto al proyecto

Blender 5.3 modela los personajes y props; Unreal solo los consume. El MCP de
Blender está declarado en `.mcp.json` junto al de Unreal, así que ambos editores
se pilotan desde la misma sesión.

Carpetas fuera de `Content/` para que Unreal no indexe los fuentes:

```
Art/Source/     descargas y exports originales, intactos (Meshy, escaneos, kitbash)
Art/Working/    .blend de trabajo, uno por personaje o set de props
Art/Previews/   renders de referencia y turnarounds
```

### Reglas de modelado

1. **El fuente no se toca.** Todo lo que llega a `Art/Source/` queda como vino;
   las correcciones viven en el `.blend` de `Art/Working/`.
2. **Pies en Z=0 y centrado en XY.** Los imports de IA llegan centrados en su
   bounding box; hay que apoyarlos en el suelo antes de riggear o exportar.
3. **Nomenclatura Blender:** `GEO-` mallas, `MSH-` datos de malla, `MAT-`
   materiales, `ARM-` armatures, `CAM-` cámaras, `LGT-` luces.
4. **Dos resoluciones por malla:** la de escultura/bake y la jugable decimada.
   Solo la jugable se exporta a Unreal.

## El personaje: CH_Astronaut

El protagonista vive en `Art/Working/CH_Astronaut.blend`. Nació de un FBX de Meshy
(imagen a 3D) y de ahí en adelante todo es trabajo propio: retopo jugable, UV, bake
de 2K, corrección de color, rig, animaciones y casco.

| Dato | Valor |
|---|---|
| Altura | 1,758 m, pies en Z=0, centrado en X |
| Cuerpo | 22.348 vértices / 45.000 tris, todo triángulos |
| Casco | 21.740 tris, pieza aparte |
| Texturas | 2048×2048: BaseColor, Normal, Roughness, Metallic |
| Esqueleto | 27 huesos, nomenclatura de Unreal |

**Las texturas no se pintan a mano: se calculan.** El atlas UV que dejó Meshy está
fragmentado, así que no hay forma de encontrar "el pecho" mirando el mapa. El método
que funciona es al revés: se eligen las caras por su posición en el modelo, se
rasterizan a espacio de textura con coordenadas baricéntricas, y dentro de esa máscara
se clasifica por color. Todo lo que se corrigió en el traje salió de ahí.

### El rig

Los huesos llevan los nombres de Unreal (`spine_01`, `clavicle_l`, `thigh_r`,
`neck_01`, `ball_l`...) para que el IK Retargeter mapee las cadenas solo y el
personaje pueda aprovechar animaciones del maniquí además de las suyas.

- **La A-pose está horneada como pose de reposo.** No hay una T-pose oculta debajo.
- Pesos: ningún vértice sin peso, máximo 4 influencias, sumas a 1,0.
- La gravedad no sale de aquí: es del cuerpo celeste (ver más arriba).

Un fallo que costó encontrar y conviene no repetir: el rig con pesos automáticos metía
el brazo en el pecho (peso medio 0,519) y en la mochila (0,472), y la pose los
deformaba. Se arregla desposando, limpiando pesos y volviendo a posar; quedó en 0,053
y 0,002.

### Las animaciones

Seis acciones en el `.blend`, exportadas una por FBX a `Art/Export/`:

| Acción | Frames | Bucle |
|---|---|---|
| `A_Idle` | 60 | sí |
| `A_Walk` | 32 | sí, 2 pasos |
| `A_Run` | 24 | sí, con fase de vuelo |
| `A_Jump` | 48 | no |
| `A_Crouch` | 16 | no, transición |
| `A_CrouchIdle` | 60 | sí |

Son de nivel greybox: la mecánica es correcta, el acabado no es de animador.

**Los ejes de rotación se midieron, no se adivinaron.** Rotando cada hueso 30 grados y
viendo adónde se movía su punta: en piernas y columna la flexión es **X**; en los
brazos el balanceo es **Z**, y Z positivo lleva el brazo hacia atrás. El eje Y es el
longitudinal del hueso y no mueve nada.

**Los pies se plantaron midiendo, no a ojo.** Las poses a mano hundían el pie hasta
6,8 cm bajo el suelo al caminar y 11,6 cm al aterrizar. La corrección mide el vértice
más bajo en cada fotograma y compensa la altura de la pelvis, iterando hasta
converger: quedan **±1,7 mm** en las fases de contacto. Lo que sube en correr y saltar
es vuelo real, no error.

### El casco

Es una pieza **separada**, no parte de la malla del cuerpo, porque el personaje se lo
quita en interiores. Se monta en un acople del hueso `head`, que en reposo está en
**(0, −0,02, 1,52)** en metros; el origen del casco está en ese mismo punto, así que el
acople va con transformación cero.

- El visor deja pasar un **5%** de luz (alpha 0,95) y necesita material **traslúcido**
  en Unreal; eso no viaja en el FBX.
- En Blender son 60 objetos emparentados al hueso; para exportar se unen en uno solo
  con 8 ranuras de material. El `.blend` guarda esa versión unida en la colección
  oculta `EXPORT_casco`.
- Los tornillos del marco van a 65,74 grados y el borde del cristal a 61,13: si se
  acercan más, **atraviesan el visor**.
### Ya está en Unreal

Importado en `Content/SpaceMount/Characters/Astronaut/`:

| Asset | Qué es |
|---|---|
| `SK_Astronaut` | malla esquelética, 1 ranura `MAT-astronaut_baked` |
| `SK_Astronaut_Skeleton` | 27 huesos |
| `SK_Astronaut_PhysicsAsset` | generado en el import |
| `SM_AstronautHelmet` | el casco, 8 ranuras de material |
| `Animations/A_Astronaut_*` | las seis secuencias |
| `Textures/T_Astronaut_*` | las cuatro texturas |
| `Materials/M_Astronaut_Body` | las cuatro texturas cableadas |
| `Materials/M_Helmet_Black` | carcasa negra, rugosidad 0,46 |
| `Materials/M_Helmet_Visor` | traslúcido, opacidad 0,95 |

Tres cosas que costaron y conviene no repetir:

- **Las rutas de `Move` y `Delete` necesitan el formato `paquete.objeto`.** Con
  `/Game/.../Asset` devuelven `false` sin error; con `/Game/.../Asset.Asset` funcionan.
- **Importar un FBX de solo esqueleto falla**: "no había nada que importar". Las
  animaciones tienen que llevar la malla dentro, y luego se borra la malla duplicada
  que el import crea junto a cada secuencia.
- **Normal, Roughness y Metallic entran como color sRGB.** Hay que ponerles
  `SRGB=false` y la compresión correcta (`TC_Normalmap` / `TC_Masks`) o el material
  ni siquiera compila.
## Cabos sueltos conocidos

- **El acople `HelmetSocket` está sin verificar.** Se creó en el hueso `head` con
  transformación cero, que es lo correcto si el casco hereda la orientación del hueso
  tal cual. Pero ese hueso lleva 92,6 grados propios de rotación, así que el casco
  puede salir girado al montarlo. Falta mirarlo en el visor y, si hace falta,
  compensarlo con `SetSocketTransform`.
- **El casco usa dos materiales, no ocho.** Tornillos, aro y foco comparten el negro
  mate de la carcasa, así que no tienen brillo metálico propio todavía.

- **`BPDA_ItemBase` está huérfano.** Lo creé como espejo en Blueprint mientras el
  módulo C++ no compilaba. Los ítems reales son de la clase C++ `UItemDataAsset`,
  así que ese Blueprint no lo usa nadie. Borrarlo cuando se confirme que no hay
  referencias. Lo mismo vale para `E_ItemType`, `S_InventorySlot` y
  `BPI_Interactable`, espejos de la misma época.
- **`L_TestSandbox` sigue con `GlobalGravityZ = -162` escrito a mano.** Ya no hace
  falta: `UCelestialBodyDataAsset` y `ASpaceMountGameModeBase` están compilados.
  Falta crear `DA_Luna`, ponerlo en el GameMode y borrar ese valor suelto.
- **El mapa de arranque del editor sigue siendo `Lvl_ThirdPerson`.** Cada vez que
  se reabre el editor hay que cargar `L_TestSandbox` a mano, y más de una prueba
  ha dado un falso negativo por contar actores en el mapa equivocado. Es un
  cambio de `DefaultEditorStartupMap` en `DefaultEngine.ini`.
- **La carpeta `Contenido planetas pruebas` lleva espacios en el nombre.** Unreal
  los admite pero da guerra al cocinar y en línea de comandos. Hay además una
  carpeta gemela `Contenido_planetas_pruebas` con las caras del skybox ya
  importadas: conviene unificarlas.
- **Los `.exr` del skybox viven dentro de `Content/`.** Por la regla del proyecto,
  el arte fuente va en `Art/Source/`; dentro de `Content/` ocupan sitio sin que
  el motor los use.
- **`8k_earth_clouds` está repetido en las ocho carpetas de planeta.** Es la misma
  textura ocho veces; una sola compartida ahorra unos 100 MB de LFS.
- **Las texturas de planeta son 8K.** Para greybox sobra con 2K o 4K; conviene
  bajarlas antes de que el repositorio pese de más.

## Cofres y barra rápida (verificado en PIE)

### Cofres
`AStorageContainerBase` es un actor con **su propio `UInventoryComponent`**: el
mismo componente que lleva el jugador, con las mismas reglas de apilado. No hay
un "inventario de cofre" aparte que pueda divergir.

- El cofre **no abre la UI**. Emite `BP_OnOpened` y el Blueprint decide qué
  widget mostrar, igual que el resto del inventario no sabe nada de UMG.
- `BP_StorageContainer` busca el menú con `GetAllWidgetsOfClass` en vez de
  castear al personaje: así el cofre no sabe quién lo abre y vale igual para un
  NPC o un dron.
- `TakeSlot`, `TakeAll` y `StoreSlot` pasan por `UInventoryComponent::TransferSlotTo`,
  que **pregunta antes de quitar**: si en la mochila solo caben 3 de 10, se mueven
  3 y los otros 7 se quedan en el cofre. Nada se evapora por el camino.
- `LootTable` es una lista de `FContainerLootEntry` (ítem, mínimo, máximo,
  probabilidad). Se tira una vez en `BeginPlay`. Con `LootSeed` distinto de 0 el
  cofre da siempre lo mismo; con 0, cambia cada partida.
- Como el pickup, se registra solo en el `UInteractorComponent` por overlap.

**Un solo widget de casilla sirve a los dos inventarios.** `WBP_InventorySlot`
tiene `InvPropio`: vacío significa la mochila del peón, relleno significa el
cofre abierto. `OnDrop` compara el inventario de origen con el de destino y
llama a `MoveSlot` si son el mismo y a `TransferSlotTo` si son distintos.

Tampoco hace falta suscribirse al cofre: `RefrescarInventario` termina llamando
a `RefrescarCofre`, y cualquier transferencia hace que la mochila emita
`OnInventoryUpdated`, así que las dos rejillas se repintan juntas.

Tres cofres en `L_TestSandbox`, 16 casillas cada uno:

| Cofre | Semilla | Botín |
|---|---|---|
| Caja de repuestos | 1101 | Chatarra 4, Helio-3 6 |
| Caja de enfermería | 2077 | Chatarra 2, Helio-3 7, Placa 3, Celda 2 |
| Caja de suministros | 0 | cambia cada partida |

| Caso probado en PIE | Resultado |
|---|---|
| Abrir con `Interact` | Panel del cofre visible, 16 celdas, nombre y peso |
| Cofre → mochila | Helio-3 x7 sale del cofre y entra en la mochila |
| Mochila → cofre | Regolito x15 sale de la mochila y entra en el cofre |

### Barra rápida
Son las **primeras 9 casillas del propio inventario**, no un array aparte. Por eso
arrastrar un objeto a la barra es un `MoveSlot` normal y no hay dos sitios donde
pueda estar la misma pistola.

`SelectedHotbarSlot` guarda la casilla empuñada y `OnHotbarSelectionChanged` avisa
al HUD. `CycleHotbarSlot` corrige el signo del módulo a mano, porque en C++
`-1 % 9` da `-1` y no `8`.

La barra va en una `UniformGridPanel` de 9 columnas anclada abajo y al centro,
siempre visible, dentro o fuera del menú. En la barra el **clic izquierdo elige**
en vez de arrastrar (`EsBarra` lo decide en `OnMouseButtonDown`), y funciona
también sobre una ranura vacía: empuñar la 4 vacía es ir con las manos libres.

| Caso probado en PIE | Resultado |
|---|---|
| Clic en la 5ª ranura | Elegida 4, objeto = Celda de energía |
| Teclas 3, 7, 9, 1 | Ranuras 2, 6, 8, 0 |
| Tecla 8 | Ranura 7 |
| Ciclar +1 y luego −9 | Vuelve a la misma ranura (la vuelta entera cierra) |

### Lo que falta en los cofres y la barra
- El objeto empuñado no se ve en la mano del personaje: la barra solo marca cuál
  es. Eso entra con el Bloque 2, cuando haya arma que sostener.
- No hay animación ni sonido al abrir el cofre; `BP_OnOpened` está libre para eso.
