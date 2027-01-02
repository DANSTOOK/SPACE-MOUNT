# Space Mount — Reglas del proyecto

Acción-RPG en tercera persona, exploración del sistema solar, año 2035.
Motor: **Unreal Engine 5.9**. Proyecto: `PrototipAI.uproject`, módulo de juego: `SpaceMount`.

## Estado actual

**Fase 1 — Greybox / Sandbox de pruebas.** Solo funcionalidad core en `L_TestSandbox`.
No se escribe lógica narrativa, cinemáticas ni misiones de los 3 capítulos todavía.

| Bloque | Sistema | Estado |
|---|---|---|
| 1 | Inventario y loot | **Verificado en PIE, incluidos los casos limite** |
| 1b | Gravedad por cuerpo celeste | **Verificado en PIE**: sale de `DA_Luna`, no del mapa |
| 1c | Cofres y barra rápida de 9 ranuras | **Verificado en PIE**, teclas 1-9 y rueda incluidas |
| 2 | Armas láser y daño | **Verificado en PIE**: disparo, enemigos, botín, desenfundar; ver más abajo |
| 2b | Retrato y HUD de vida | **En el HUD**, con el retrato renderizado en Blender |
| 2c | Muerte, reaparicion y tres animaciones de caida | **Verificado en PIE**, con fisica de ragdoll horneada |
| 3 | Crafteo | **Verificado en PIE**: 7 recetas, banco de trabajo y panel |
| 4 | Guardado y carga de partida | **Verificado en PIE**: F5 y F9, mochila, cofres, suelo y recetas |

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
| **F** | Recoger del suelo, y pasar la casilla marcada al otro inventario (`IA_Interact`) |
| **E** | Abrir y cerrar la mochila, y abrir y cerrar el cofre o el banco que estés mirando (`IA_Inventory`) |
| **C** | Abrir y cerrar el panel de fabricación a mano (`IA_Craft`) |
| **1**–**9** | Elegir ranura de la barra rápida (`IA_HotbarSlot`) |
| **Rueda** | Pasar de ranura en ranura (`IA_HotbarCycle`) |
| WASD | Mover |
| Espacio | Saltar |

**E abre contenedores, F no.** Antes F abría cualquier cosa que tuviera delante,
así que al apuntar a un cofre no podías recoger lo que tenías a los pies. Ahora
el reparto es por **qué** es el objetivo, no por qué clase tiene:
`RecogerDelSuelo` ignora todo lo que lleve un `UInventoryComponent`, y el E del
personaje llama a `TryInteract` solo cuando el objetivo sí lo lleva. No se
castea a `AStorageContainerBase`, así que un dron o una terminal con almacén
funcionan igual sin tocar nada.

Efecto que conviene conocer: **con un cofre a la vista, F no recoge el objeto
que tienes al lado** hasta que mires al objeto. El cofre es el mejor objetivo y
F lo salta a propósito.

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
Cada celda es un `WBP_InventorySlot` que se crea en `RefrescarInventario` y sabe
pintarse sola con su evento `Rellenar`. La UI sigue sin conocer el catálogo:
recorre `GetSlots()` y ya está.

**La rejilla empieza en la casilla 9, no en la 0.** Las nueve primeras son la
barra rápida, y pintarlas en los dos sitios hacía creer que el objeto estaba
duplicado. Cada casilla se ve en un sitio y en uno solo: la rejilla salta
`_array_index < GetHotbarSize()` y corre la posición (`_pos = índice − tope`),
pero el recuento de «casillas usadas» sigue siendo sobre las 40, porque la barra
es parte de la mochila aunque se dibuje abajo.

**La celda tiene dos capas, no un texto.** `SlotBorder` → `SlotStack` (un
`Overlay`) → `SlotLabel` (nombre, arriba, fuente 6, centrado) y `QtyLabel`
(cantidad, abajo a la derecha, fuente 11 en negrita). Con un solo `TextBlock` la
cantidad no podía ir a otro tamaño que el nombre, y es la cantidad lo que se
busca de un vistazo. El borde recorta a sus límites: sin eso, un nombre largo
como «Cortador de plasma» se comía la cantidad.

**El color lo pone la familia del ítem, no el ítem.** `ColorDeTipo` mapea
`EItemType` a un color con un `select`, y `ColorEnReposo` decide qué color le
toca a la casilla cuando no está marcada. Con veintidós ítems, veintidós colores
no se distinguen; cinco familias sí:

| Familia | Color |
|---|---|
| Recurso | azul |
| Consumible | verde |
| Herramienta | ámbar |
| Arma | rojo |
| Artefacto | morado |

**Medidas:** celda 64×44 en la mochila y el cofre, 64×54 en la barra. Se
encogieron antes a la mitad (50×34 y 50×44) y se subieron después, porque a 50
de ancho un nombre de ítem no cabía. Salen de `MinDesiredSlotWidth` y
`MinDesiredSlotHeight` de cada `UniformGridPanel`; la casilla no tiene medida
propia ni `SizeBox`, por eso la barra puede ser más alta que la mochila sin que
`WBP_InventorySlot` sepa nada.

Los dos paneles van **anclados al centro**, el cofre pegado
al eje por su derecha y la mochila por su izquierda, con 30 px entre ellos;
anclados a los bordes de la pantalla se habrían separado al ensanchar. Los dos
se **ajustan a su contenido**, así que un cofre de 8 casillas no deja medio
panel vacío y uno de 24 no se sale.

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

Tres cosas que costaron encontrar y conviene no volver a pisar:

- **El `UserWidget` de la casilla tenía `SelfHitTestInvisible`.** Con eso sus
  eventos de ratón (`OnMouseButtonDown`, `OnDragDetected`, `OnDrop`) no se
  disparan nunca, aunque los hijos sí se vean. Tiene que ser `Visible`.
- **El pin `DragKey` de `DetectDragIfPressed` nace vacío.** En el editor el nodo
  aparece con el botón izquierdo puesto, pero creado por código llega sin tecla
  y el arrastre no arranca jamás. Hay que escribir `"LeftMouseButton"` a mano.
- **Slate exige mover 5 px antes de dar por empezado un arrastre**, y ese mínimo
  está forzado en el motor (`SetupPhysicalSensitivities`: `max(1 mm, 5 px)` en
  escritorio). No es variable de consola ni opción del proyecto: solo se cambia
  con `FSlateApplication::SetDragTriggerDistance`, desde C++. Con el mínimo de
  serie el inventario se sentía pastoso.

### El umbral de arrastre

`USpaceMountUIStatics` (en `Core/`) existe solo para eso: lo que Slate no deja
tocar desde Blueprint. El menú lo baja a **2 px** en su `Construct` y lo devuelve
en su `Destruct`.

- **No puede ser 0.** Con cero, un clic quieto ya cuenta como arrastre y se come
  el clic que marca la casilla. Dos píxeles arrancan casi al pulsar sin perder
  el clic.
- **Hay que devolverlo.** El umbral es de toda la aplicación, no del widget: sin
  `RestoreDragTriggerDistance`, el editor se queda con el del juego al parar la
  partida.
- El módulo necesita `Slate` y `SlateCore` en `SpaceMount.Build.cs`; `Engine`
  no basta para incluir `SlateApplication.h`.

### La casilla marcada

Marcar **no es empuñar**. La barra rápida dice qué llevas en la mano
(`SelectedHotbarSlot`); la casilla marcada dice sobre qué va a actuar la
siguiente tecla, que es lo que hacía falta para ver cuál del cofre estás
cogiendo. En la rejilla el clic izquierdo marca (borde amarillo) y **F** la pasa
al otro lado; en la barra el clic empuña en vez de marcar (`EsBarra` lo decide
en `OnMouseButtonDown`).

**Vive en `UInventoryComponent`, no en el widget** (`GetMarkedSlot` /
`SetMarkedSlot` / `ClearMarkedSlot`): cada refresco destruye y recrea las celdas,
así que una marca guardada en la celda no sobreviviría a un repintado. Una
casilla que se vacía deja de estar marcada sola, de modo que nadie tiene que
acordarse de desmarcar después de cada traspaso.

`TraspasarMarcada` mira primero el cofre y luego la mochila, así que **una sola
tecla sirve para las dos direcciones**: si hay algo marcado en el cofre, F lo
trae; si no, manda al cofre lo marcado en la mochila.

### Arrastrar a una casilla concreta

`TransferSlotTo` reparte con `AddItem`, que decide él dónde cae. Eso bastaba para
«coger todo», pero arrastrar del cofre a la ranura 5 de la barra tiene que caer
**en la 5**. Para eso está `TransferSlotToIndex`, con las mismas reglas que
`MoveSlot` dentro de un inventario: misma pila apila lo que quepa, destino vacío
la ocupa, ítem distinto las intercambia — y el intercambio solo con la pila
entera, porque media pila intercambiada no significa nada. Respeta `bUnique` por
los dos lados, para que nadie acabe con dos pistolas.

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

**El aspecto del objeto tirado sale del ítem, no del actor.** Los pickups
colocados en el mapa llevaban su material puesto **a mano, actor por actor**
(`MI_Pickup_Chatarra`, `_Helio3`, `_Moscovio`), y el catálogo no guardaba
ninguno: lo que generabas al soltar nacía sin material y salía con el
cuadriculado gris por defecto del motor, y a escala 1,0 cuando los del mapa
están a 0,6. Ahora `UItemDataAsset` tiene `WorldMaterial` junto a `WorldMesh`, y
`APickupActorBase::ApplyItemVisuals` los aplica al nacer **y** al recibir su
ítem — las dos, porque un pickup generado recibe el suyo después del `BeginPlay`.

Los 22 ítems lo tienen relleno: el suyo propio si lo tenían, el de su familia si
no (`MI_Pickup_Recurso`, `_Consumible`, `_Herramienta`, `_Arma`, `_Artefacto`).
Son soft refs pero se cargan de forma **síncrona**: son soft para no cargar el
catálogo entero al arrancar, y cuando el pickup ya existe su aspecto hace falta
en ese mismo fotograma, no un rato después.

| Caso | Resultado |
|---|---|
| Arrastrar a TIRAR | Helio-3 x24 sale de la mochila, pickups **21 → 22** |
| Soltar fuera del panel | Chatarra x9 sale, pickups **22 → 23** |
| Volver a recogerlo | Vuelve a la mochila con F |

### Lo que falta en la mochila

- No hay iconos: las celdas son texto de color, no imágenes. `Icon` existe en
  `UItemDataAsset` y está vacío en los 22 ítems.
- No hay límite de peso: `GetTotalWeight` informa, pero nada lo usa para frenar.
- **Ninguna de estas pruebas se ha hecho con ratón de verdad en esta tanda.** El
  arrastre a ranura concreta, el clic que marca y el F que traspasa se
  comprobaron llamando al C++ y mirando el resultado, no arrastrando.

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

**Ya no es provisional.** `L_TestSandbox` tenía `GlobalGravityZ = -162`
escrito a mano; ahora su `WorldSettings` no declara gravedad ninguna
(`bGlobalGravitySet` en falso) y el valor lo escribe el GameMode al arrancar,
leyéndolo de `DA_Luna`. No añadir mapas con la gravedad a mano.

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
Art/Scripts/    scripts de Blender que hay que poder volver a correr (el ragdoll
                de las muertes, su export y su render de revision)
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
| `Animations/Locomotion/` | `A_Astronaut_Idle`, `_Walk`, `_Run` |
| `Animations/Jump/` | `A_Astronaut_JumpStart`, `_JumpLoop`, `_JumpLand`, `_Jump` |
| `Animations/Crouch/` | `A_Astronaut_Crouch`, `_CrouchIdle` |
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

### El astronauta ya es el personaje jugable

El maniquí está sustituido **dentro de `BP_ThirdPersonCharacter`**, no en un
Blueprint nuevo. Es deliberado: ese Blueprint es el que lleva el
`UInventoryComponent`, el `UInteractorComponent` y el input de la barra rápida,
todo verificado en PIE. Cambiar el peón del GameMode por un `ACharacter` recién
creado habría dejado fuera los bloques 1, 1c y toda esa prueba.

Lo que cambió en ese Blueprint:

| Qué | Valor |
|---|---|
| `CharacterMesh0` → malla | `SK_Astronaut` |
| Posición relativa | `(0, 0, −88)`, pies al fondo de la cápsula |
| Rotación relativa | yaw **−90°**, para que mire a +X |
| Componente `Casco` | `SM_AstronautHelmet`, hijo de la malla |

`BP_Astronaut` existe en `Characters/Astronaut/` como **`ACharacter` limpio de
referencia**, con la misma malla y el mismo casco. No lo usa el GameMode; sirve
para cuando el personaje se separe de la plantilla.

**El casco se engancha al hueso en `BeginPlay`, no en el panel de componentes.**
`AttachSocketName` no está expuesto a las herramientas del editor
(«is not marked for Blueprint or editor access»), así que no se puede fijar el
acople desde el panel por MCP. En su lugar hay un `AttachComponentToComponent`
(destino `Casco`, padre `Mesh`, socket `HelmetSocket`, las tres reglas en
**SnapToTarget**) insertado **entre `BeginPlay` y el `CreateWidget` que ya
estaba**, para no romper esa cadena. Sin SnapToTarget el casco heredaría su
desplazamiento relativo encima del socket y acabaría al doble de altura.

La posición relativa `(0, 2, 152)` del componente es la del hueso `head`
traducida de Blender, `(0, −0,02, 1,52)` m, con la conversión `(x, y, z) →
(x, −y, z) × 100`. Sirve para que el casco se vea en su sitio **en el editor**,
donde el `BeginPlay` no corre; en juego manda el socket.

**El acople sale derecho con rotación cero.** Era el cabo suelto: el hueso
`head` lleva 92,6° propios en Blender y cabía que el casco saliera girado. Se
comprobó en el visor con el casco montado y asienta bien, sin compensación.

### El Animation Blueprint

`ABP_Astronaut` vive en `Characters/Astronaut/`, sobre `SK_Astronaut_Skeleton`, y
es el `AnimClass` de la malla tanto en `BP_ThirdPersonCharacter` como en
`BP_Astronaut`. Sustituye al `AnimationSingleNode` que dejaba al personaje en
pose de idle mientras andaba.

Tres variables, escritas una vez por fotograma en `BlueprintUpdateAnimation`:

| Variable | De dónde sale |
|---|---|
| `Speed` | `VSizeXY` de la velocidad del peón |
| `bIsFalling` | `IsFalling` del `CharacterMovement` |
| `bIsCrouching` | `bIsCrouched` del `Character` |

**`Speed` es la velocidad horizontal, no el módulo del vector.** Con la gravedad
lunar la caída acumula mucha velocidad vertical; usando `VSize` el personaje
habría pasado a correr en pleno salto. La fase aérea la decide `bIsFalling`, no
la rapidez.

La máquina de estados `Locomotion` tiene **cinco** estados: `Idle`,
`CrouchIdle`, `Moving` (el BlendSpace de andar y correr, ver más abajo) y los
tres del salto, cuyas transiciones se listan en su propia sección:

| Transición | Regla | Mezcla |
|---|---|---|
| Idle → Moving | `Speed > 10` y no agachado | 0,15 s |
| Moving → Idle | `Speed <= 10` | 0,15 s |
| Idle ↔ CrouchIdle | `bIsCrouching` | 0,2 s |
| Idle/Moving → JumpStart | `bIsFalling` | 0,1 s |

`A_Astronaut_Crouch`, la transición de 16 fotogramas, **no se usa**: el salto de
Idle a CrouchIdle lo cubre el crossfade de 0,2 s. Queda para cuando el agachado
necesite entrada propia.

### Lo que la primera prueba en PIE destapó

Montar el AnimBP no bastó: la primera partida sacó tres fallos, los tres
medidos en el PIE vivo, no deducidos.

**El casco salía cien veces más grande.** El `AttachComponentToComponent` llevaba
la regla de escala en `SnapToTarget`, así que el casco adoptaba la escala del
socket en vez de la suya. Medido en PIE: escala de mundo `(100, 100, 100)` con
escala relativa 1. Ahora la regla de escala es **`KeepWorld`**; la de posición y
la de rotación siguen en `SnapToTarget`, que es lo que de verdad hace falta.
El `HelmetSocket` en sí está bien: cuelga de `head` con transformación identidad.

**El idle tenía los brazos en A-pose.** No era que el AnimBP no evaluara: en PIE
`Speed` valía 0, el estado era Idle y la secuencia avanzaba. El problema era la
animación: el brazo salía a **34° de la vertical**, que es la pose de reposo del
rig. Un idle de pie quiere los brazos colgando. Corregido en las seis acciones
con una aducción de **−22° en X** sobre el `upperarm`; el idle queda en **14°/10°**.

**Los dos brazos braceaban a la vez.** En `A_Run` y `A_Walk` el `upperarm`
izquierdo y el derecho tenían el mismo balanceo en el mismo fotograma, así que
el personaje corría con los dos brazos adelante y los dos atrás. Las piernas sí
estaban bien opuestas. El braceo se ha **reescrito desde la fase de las piernas**:
el brazo copia el muslo contrario, con ganancia 1,4 al correr y 1,0 al andar.
Además el codo estaba recto: ahora lleva **88° al correr y 39° al andar**.

**Tres medidas que evitan volver a adivinar los ejes:**

| Qué | Resultado |
|---|---|
| Hacia dónde mira el personaje | **−Y**, medido por la dirección de `ball_l` (los dedos del pie) |
| Aducción del `upperarm` (subir/bajar el brazo) | eje **X**; X negativo pega el brazo al cuerpo |
| Balanceo del `upperarm` (adelante/atrás) | eje **Z**, y el signo está **espejado** entre izquierda y derecha |

Ese espejo es justo lo que causó el braceo en fase: al animar se le había puesto
el signo contrario a cada lado creyendo que hacía falta, y el resultado fue que
los dos brazos iban juntos.

**Las acciones están en euler, no en quaternion.** `pose.bones[...].rotation_euler`,
y no todos los huesos tienen las tres curvas: hay acciones que animan solo Y y Z
del brazo. Escribir una clave en un índice que no existía sin mirar los otros dos
**borra** la animación de esos canales. Hay que componer la rotación entera
(euler → matriz → delta → euler) en vez de sumar a un solo canal.

### Lo que la segunda prueba en PIE destapó: el encorvado

Con los brazos ya corregidos, el vídeo de la partida mostró al personaje
andando y corriendo doblado hacia delante, casi mirando al suelo. No era la
cámara: la inclinación estaba **escrita en las animaciones**.

| Acción | Columna antes | Columna ahora |
|---|---|---|
| `A_Walk` | 18,2° | **8,4°** |
| `A_Run` | 30,2° | **14,5°** |
| `A_CrouchIdle` | 39,2° | **31,4°** |
| `A_Idle` | 5,2° | sin tocar |

Treinta grados es postura de esprint de velocista, no de carrera normal, y la
cabeza solo compensaba catorce, así que el personaje corría mirándose las botas.
Los valores se midieron como el ángulo del hueso `spine_02` respecto a la
vertical, no a ojo.

**La corrección escala las claves, no las sustituye.** Se multiplica la curva X
de `spine_01`, `spine_02`, `spine_03` y `neck_01` por un factor, así que el
ritmo de la animación se conserva y solo baja la amplitud. Hicieron falta dos
pasadas porque el factor correcto no se adivina: la pose de reposo ya aporta
unos 5° que no se escalan.

**No todas las acciones animan los cuatro huesos de la columna.** `A_Walk` solo
tiene curva en `spine_01`; `A_Run`, en `spine_01` y `spine_02`. Por eso el bucle
salta los huesos sin curva en vez de crearlas: crear una curva donde no la había
mete una pose nueva en vez de atenuar la que hay.

### El fallo más caro: exportar sin limpiar la pose

El personaje salía flotando y medio agachado **estando en `Idle`**. No era la
máquina de estados: en la partida `Speed` valía 0, `bIsFalling` y `bIsCrouching`
eran falsos y la columna estaba a 0,4°. Lo que fallaba era la altura — el hueso
`foot_l` estaba a **65,8 cm** cuando con la cápsula a 117,15 y media altura 88
tenía que estar a 29,15.

La causa: **`A_Idle` no anima las piernas.** Sus únicas curvas son pelvis,
columna, clavículas, brazos y dedos. En Blender, un hueso sin curva conserva lo
último que tuviera la pose, y cambiar de acción **no lo devuelve al reposo**. Al
exportar en bucle, cada acción se llevaba congelada la pose que dejó la
anterior: el idle salió con las rodillas a 14,5° y 53,2°, una pose de carrera.

Medido, la suela sobre el suelo antes y después de limpiar:

| Acción | Antes | Después |
|---|---|---|
| `A_Idle` | **+27,6 cm** | 0,0 cm |
| `A_Walk` | 0,0 cm | 0,0 cm |
| `A_CrouchIdle` | −0,6 cm | +0,4 cm |

**Regla: antes de asignar cada acción para exportar, devolver todos los huesos
al reposo** (`rotation_euler`, `rotation_quaternion`, `location` y `scale`).
Son cuatro líneas y evitan que una acción contamine a la siguiente.

### Los dos lados llevaban la misma curva

En `A_Jump`, `A_Crouch` y `A_CrouchIdle` el brazo izquierdo y el derecho tenían
**las mismas claves, con los mismos valores**. Como el eje Z está espejado entre
lados, valores iguales mueven los brazos en sentidos opuestos: al saltar, uno se
abría a 20,6° y el otro se pegaba al cuerpo a 2°.

El lado derecho se ha reconstruido como espejo del izquierdo: **X e Y se copian
tal cual, Z se invierte**. X no está espejado — eso también se midió, no se
supuso. Las tres acciones quedan simétricas (20,6° / 21,2° en el salto).

### Los 2 cm de despegue: la cápsula mide 90, no 88

El personaje flotaba un par de centímetros. No era la animación: en `A_Idle` la
suela está exactamente en 0. Era aritmética del Blueprint.

| Dato | Valor |
|---|---|
| Media altura de la cápsula de `BP_ThirdPersonCharacter` | **90** |
| Posición relativa de la malla que tenía puesta | **−88** |
| Punto más bajo de `SK_Astronaut` respecto a su origen | 0,03 cm |

La cápsula apoya su fondo en el suelo a `actor_z − 90`, pero la malla colgaba de
`actor_z − 88`, así que los pies quedaban 2 cm por encima. **La posición de la
malla no es un número fijo: es menos la media altura de la cápsula.** Ahora se
deriva de ella, así que si la cápsula cambia, la malla la sigue.
`BP_Astronaut` tiene cápsula de 88 y malla en −88, que ya era coherente.

### Las manos caían por delante del cuerpo

Con los brazos ya bajados, las manos seguían yéndose hacia el abdomen. Medido
desde la pelvis en `A_Idle`: 34,3 cm a un lado pero **10,4 cm por delante**. Lo
lateral estaba bien; lo que sobraba era el adelantamiento.

Se corrige en el **antebrazo**, no en el hombro: +12° en Z en el izquierdo y −12°
en el derecho, que es el mismo eje espejado de siempre. Las manos quedan a 35 cm
a los lados y **4,9 cm por delante**, colgando junto a la cadera.

`A_Idle` se ha espejado además como el salto y el agachado, porque sus curvas
eran distintas por lado y una mano caía 5 cm más adelante que la otra. Un idle
de pie no tiene motivo para ser asimétrico.

**El casco no sale en la vista previa del Animation Blueprint, y es normal.** Ese
editor solo muestra la malla esquelética; el casco es un `StaticMeshComponent`
del Blueprint del personaje que se engancha en `BeginPlay`. Que falte ahí no
dice nada del casco.

### El casco no asentaba: el socket heredaba 92,6° del hueso

El casco salía mal puesto y dejaba ver pelo por la nuca. No era la malla del
casco: medido en Blender con el casco colocado donde lo pone el socket, la
carcasa cubre la nuca entera.

Era el acople. `HelmetSocket` colgaba de `head` con transformación identidad,
pero **el propio hueso `head` lleva 92,6° de roll en la pose de referencia**, así
que la transformada de mundo del socket era `roll 92,6°`. Como el casco se
acopla con `SnapToTarget` de rotación, en juego salía volcado casi noventa
grados.

| Medida en la pose de referencia | Antes | Ahora |
|---|---|---|
| Rotación relativa de `HelmetSocket` | 0, 0, 0 | **roll −92,6°** |
| Rotación de mundo del socket | roll **92,6°** | 0, 0, 0 |

La compensación va en el socket, no en el Blueprint: así el casco sale derecho y
**sigue girando con la cabeza**, que es lo que se perdería quitando el
`SnapToTarget`. La malla del casco no se ha tocado.

### Correr y andar daban un tirón cada vuelta: faltaba la clave de cierre

El bucle de carrera se notaba «buggeado» una vez por segundo. Medido: al pasar
del último fotograma al primero los huesos saltaban **entre 2,4 y 3,6 veces** lo
que se mueven en un fotograma normal.

Las claves de las piernas van **cada 4 fotogramas**, y el ciclo son 6 tramos =
**24 fotogramas** en `A_Run` y 8 tramos = **32** en `A_Walk`. La duración del
clip era correcta; lo que faltaba era la clave del cierre. La última clave
estaba en el **21** (resp. 29), así que la pierna se quedaba congelada tres o
cuatro fotogramas y luego pegaba el salto.

La corrección añade en cada curva cíclica una clave en el fotograma **N+1** con
el valor del fotograma 1, y exporta el rango 1..N. El ciclo cierra entonces
exacto:

| | Antes | Ahora |
|---|---|---|
| Desajuste del fotograma N+1 con el 1 | — | **0,000°** |
| Salto del último fotograma al primero (`A_Run`) | 2,7× un paso | **0,8×** |
| Salto del último al primero (`A_Walk`) | 3,0× un paso | **0,7×** |

**Ojo con recortar claves para «ajustar» el periodo.** Lo intenté y salió peor:
borrar las claves pasadas del fotograma 21 dejó a `calf_r` interpolando desde la
clave del 17, con un salto de 62°. Las curvas no comparten posiciones de clave;
hay que añadir el cierre, nunca podar el final.

**El braceo se regenera sobre el ciclo completo.** Antes lo generé sobre 24
fotogramas cuando creía que el periodo de las piernas era 20, así que los brazos
no cerraban con ningún periodo (13-14° de error). Ahora se calcula desde la fase
del muslo contrario muestreada en 1..N+1, de modo que hereda el periodo exacto
de las piernas por construcción.

### La aducción era distinta en cada brazo

Los brazos se pegaban al cuerpo al arrancar las animaciones. La aducción en X
del `upperarm` había quedado **asimétrica** en correr y andar, porque la tomé de
la curva vieja de cada lado:

| Acción | Aducción izq/der | Separación lateral |
|---|---|---|
| `A_Run` antes | −8,7° / −25,7° | 30,2° / **4,5°** |
| `A_Walk` antes | −17,8° / −23,8° | 19,3° / **4,2°** |

Ahora es **−14° en los dos lados y en las seis acciones**, y de paso más abierta
que los −22° anteriores: el idle pasa de 12° a **20°** de separación, simétrico.

### El salto, partido en tres: despegue, vuelo y aterrizaje

Con un solo `A_Jump` de 1,96 s en un estado que reproduce en bucle, un vuelo
lunar —que dura bastante más— repetía el clip entero varias veces. El reparto
en tres estados es lo que arregla eso: el vuelo se alarga por sí solo porque es
el único que va en bucle.

Los cortes salen de la curva de la pelvis de `A_Jump`, no de ojo:

| Fotogramas | Qué pasa | Va a |
|---|---|---|
| 1-7 | la pelvis baja de 96 a 80: agachada previa | **se descarta** |
| 8-16 | sube de 86 a 108: impulso | `A_JumpStart`, 0,33 s |
| 17-24 | se queda en 97-96, rodilla a −72: vuelo | base de `A_JumpLoop` (ver «El bucle de vuelo rebobinaba») |
| 25-48 | estira, encaja a 81 y se recupera | `A_JumpLand`, 0,96 s |

**La agachada previa se descarta a propósito.** El salto entra en el estado por
`bIsFalling`, que ya es cierto cuando el personaje ha despegado, así que esos
siete fotogramas se habrían reproducido en el aire: el personaje se agacharía
mientras sube.

Los empalmes están medidos, no supuestos:

| Empalme | Diferencia |
|---|---|
| El bucle consigo mismo | **0,00°** |
| Despegue → vuelo | 3,96° (un paso normal) |
| Vuelo → aterrizaje | 2,32° |
| Aterrizaje → idle | 2,00° |

**`bLoopAnimation` va a `false` en despegue y aterrizaje.** Es el valor por
defecto del `SequencePlayer` el que hacía que el salto se repitiera; sin
tocarlo, partir el clip no habría servido de nada.

La salida del despegue usa el getter de transición
`TimeRemainingRatio` (`< 0.2`), que es lo que la documentación de Epic ofrece
para encadenar un clip de una sola pasada con uno en bucle. Las dos salidas del
despegue llevan **prioridad**: aterrizar (`PriorityOrder` 0) gana a pasar al
vuelo, para que un salto corto no se quede colgado en el bucle.

| Transición | Regla | Mezcla |
|---|---|---|
| Idle/Walk/Run → JumpStart | `bIsFalling` | 0,1 s |
| JumpStart → JumpLand | no `bIsFalling` (prioridad 0) | 0,1 s |
| JumpStart → JumpLoop | `TimeRemainingRatio < 0,2` | 0,1 s |
| JumpLoop → JumpLand | no `bIsFalling` | 0,12 s |
| JumpLand → JumpStart | `bIsFalling` (prioridad 0) | 0,1 s |
| JumpLand → Walk | ratio < 0,25 y `Speed > 10` | 0,15 s |

### Las animaciones viven en una carpeta por estado

`Animations/` ya no es una lista plana: hay una subcarpeta por bloque de la
máquina de estados, porque van a entrar muchas más secuencias y mezclarlas en
un solo sitio se vuelve inmanejable.

```
Animations/
  Locomotion/   A_Astronaut_Idle, _Walk, _Run
  Jump/         A_Astronaut_JumpStart, _JumpLoop, _JumpLand, _Jump
  Crouch/       A_Astronaut_Crouch, _CrouchIdle
```

`A_Astronaut_Jump`, el clip entero de 48 fotogramas, se queda en `Jump/` como
**fuente de los tres cortes**; la máquina de estados ya no lo usa.

**El movimiento se hace con `EditorAssetLibrary.rename_asset`**, que arrastra
las referencias: las siete rutas del `SequencePlayer` del AnimBP se
reescribieron solas y se comprobó leyéndolas después. Las rutas van en formato
`paquete.objeto` en origen y destino, como todo `Move` por MCP.

**Al reimportar hay que apuntar a la subcarpeta.** El `destination_path` de la
tarea de import es ahora `Animations/<grupo>`; con la ruta vieja el import
crearía duplicados sueltos en la raíz en vez de reemplazar.

**El registro de assets va con retraso tras mover carpetas.** `list_assets` y
`does_asset_exist` devolvieron vacío y falso durante un rato mientras
`load_asset` sí resolvía los mismos paquetes. El disco manda: comprobar ahí
antes de dar por rota una referencia.

### El idle leía como pose A: el codo estaba recto

Con los brazos ya simétricos, el idle seguía pareciendo una pose A. Medido en la
secuencia importada, el culpable no era el hombro sino el codo: `lowerarm` a
**7,1°**, es decir el brazo recto como un palo.

| | Antes | Ahora |
|---|---|---|
| Flexión del codo (`lowerarm` Z) | 7,1° | **34,8°** |
| Separación lateral del brazo | 20° | 14,5° |
| Mano por delante de la pelvis | 4,9 cm | 4,2 cm |

**Flexionar el codo sin más echa las manos al abdomen.** Con 25° de codo las
manos se iban a 18,2 cm por delante, que es justo el defecto corregido antes.
La solución lleva las dos cosas juntas: **codo 22° y hombro 14° hacia atrás**
(eje Z del `upperarm`, espejado por lado), que deja el codo claramente
flexionado y la mano a 4,2 cm, junto a la cadera.

En el salto solo se fija el codo: el balanceo del brazo se conserva, porque
poner también un hombro constante borraría la animación de los brazos.
| JumpLand → Idle | ratio < 0,25 y `Speed <= 10` | 0,15 s |

### Andar y correr son un BlendSpace, no dos estados

`Walk` y `Run` han desaparecido como estados. En su lugar hay uno solo,
`Moving`, con un `BlendSpacePlayer` que reproduce
`BS_Astronaut_Locomotion` alimentado por la variable `Speed`.

El motivo no es la elegancia: con umbrales, una velocidad que oscile alrededor
del umbral hace entrar y salir del estado `Run` continuamente, que es un
parpadeo. Mezclando no hay salto de clip en ningun punto, sino una mezcla real.

| Eje `Speed` | Qué se reproduce |
|---|---|
| 0 | idle puro |
| 50 | 52% idle + 48% andar |
| 105 | andar puro |
| 200 | **51% andar + 49% correr** |
| 300 | correr puro |

Los pesos están comprobados con `GetSampleWeightsAtPosition`, no supuestos.

**Las muestras no están puestas a ojo: son la velocidad que cada clip
representa de verdad.** Medida la separación máxima entre pies y dividida por
la duración del ciclo:

| Clip | Zancada | Ciclo | Velocidad que representa |
|---|---|---|---|
| `A_Walk` | 70,2 cm | 1,33 s | **105 cm/s** |
| `A_Run` | 72,9 cm | 1,00 s | **146 cm/s** |

Por eso `A_Walk` va en 105: a esa velocidad el pie pisa donde toca y no patina
nada. Nótese que la zancada de correr (72,9) apenas supera la de andar (70,2):
ese clip es «correr» sobre todo por cadencia, no por amplitud.

### MaxWalkSpeed bajó de 600 a 300

El personaje corría a **600 cm/s** cuando el clip de correr representa 146: los
pies patinaban cuatro veces. El BlendSpace no arregla eso — sólo quita el salto
entre clips —, así que se bajó la velocidad del propio personaje.

| | Antes | Ahora |
|---|---|---|
| `MaxWalkSpeed` | 600 | **300** |
| `MaxWalkSpeedCrouched` | 300 | **150** |

Cambiado en `BP_ThirdPersonCharacter` y en `BP_Astronaut`, para que los dos
coincidan. A 300 el patinaje queda en 2×, que a ojo no se nota; llevarlo a 146
habría dejado al personaje demasiado lento para jugar.

De paso se arregla un sinsentido: el umbral viejo de `Run` estaba en 300, que
era **exactamente `MaxWalkSpeedCrouched`**. El personaje se pasaba media barra
de velocidad en «andar» y sólo el último tramo corriendo.

### El bucle de vuelo rebobinaba y cabeceaba

En PIE, al quedarse en el aire la animación daba un tirón y repetía un pequeño
cabeceo. Eran dos fallos sumados, los dos medidos en el clip, no deducidos:

- **El fotograma 9 era copia exacta del 1** y se exportaron los nueve, así que
  Unreal sostenía esa pose dos fotogramas en cada vuelta: un tirón cada 0,33 s.
- **El clip no era un ciclo.** Eran los fotogramas 17-24 de `A_Jump`, un tramo
  de movimiento continuo en el que la pelvis sigue asentándose. Forzarle una
  clave de cierre igual al fotograma 1 lo hacía **rebobinar**: `spine_01`
  recorría 3,87°, la pelvis 4,65°, y la cabeza volvía de golpe a −0,62°. Eso era
  el cabeceo.

La lección es distinta de la del ciclo de carrera: **ahí faltaba la clave de
cierre; aquí el tramo no era cíclico de origen y ninguna clave lo arregla.**
Un trozo de una curva que avanza no se convierte en bucle cerrándolo a la fuerza.

`A_JumpLoop` se ha rehecho como **pose sostenida con respiración**: se toma la
pose de vuelo ya asentada (fotograma 21 de `A_Jump`) como base constante y se le
suma un seno sobre `spine_01` (±2°), `spine_02` (±1°) y `head` (±1,2°). El seno
**cierra por construcción**, porque `sin(2π) = sin(0)`:

| | Resultado |
|---|---|
| Fotogramas exportados | 16 (0,625 s), sin duplicado |
| Salto del último fotograma al primero | 0,765° |
| Paso normal entre fotogramas | **0,765°** |

Que el salto al cerrar sea **idéntico** a un paso normal es la definición de un
bucle limpio, y aquí sale gratis: un seno muestreado en N puntos envuelve con
exactamente un paso.

## El blaster placeholder

Un blaster sci-fi descargado, de relleno hasta que el Bloque 2 tenga arma
propia. Vive en `Content/SpaceMount/Systems/Combat/Weapons/Blaster/`:

| Asset | Qué es |
|---|---|
| `SM_Blaster` | malla estática, 48.096 tris, una ranura de material |
| `Materials/M_Blaster` | los cinco canales cableados |
| `Textures/T_Blaster_*` | BaseColor, Normal, Roughness, Metallic, Emissive, 4096² |

**Los fuentes están en `Art/Source/Weapon_Blaster/`, no en `Content/`.** Llegaron
dentro de `Content/SpaceMount/guns` (el FBX, las cinco JPEG y el .zip, 36 MB) y
se movieron por la regla del proyecto: dentro de `Content/` ocupan sitio sin que
el motor los use. Queda la carpeta `guns` vacía, pendiente de borrar.

**El FBX venía a un quinto de su tamaño.** Importado tal cual medía **8 cm de
largo**: un blaster de juguete. Se reimportó con `import_uniform_scale = 5.0` y
queda en **39,8 × 20,0 × 9,3 cm**, que es una pistola grande creíble. La escala
va en el import, no en el actor, para que cualquier Blueprint que lo use la
herede.

**Roughness y Metallic entraron como sRGB otra vez.** Es el mismo fallo que con
el astronauta, y conviene saber que **el import acierta con el Normal y falla
con los demás**: detecta «Normal» por el nombre del archivo y le pone
`SRGB=false` y `TC_Normalmap` solo, pero Roughness y Metalness se le cuelan como
color. Corregidos a `SRGB=false` y `TC_Masks`.

**El emisivo va multiplicado por un parámetro.** `EmissiveIntensity`, por
defecto 5,0, para graduar el brillo de las luces del arma sin volver a tocar la
textura ni recompilar.

### Lo que le falta al blaster

- **El pivote no está en la empuñadura.** El origen de la malla queda a 7,8 cm
  en X del centro del volumen, así que al engancharlo a la mano habrá que
  compensar en la transformada del socket, como pasó con el casco.
- **Nadie lo ha mirado renderizado.** Los cinco canales están conectados y el
  material compila, pero no se ha comprobado en el visor que las texturas pinten
  lo que deben ni que la normal no esté invertida.
- **Pesa de más para greybox.** Cinco texturas de 4K y 48.096 triángulos para un
  placeholder; si el repositorio se resiente, bajarlas a 1K o 2K es inmediato.
- **No se puede empuñar todavía.** No hay socket en la mano del astronauta, ni
  Blueprint de arma, ni lo enlaza la barra rápida. Eso es el Bloque 2.

## El retrato del HUD

El busto del astronauta que acompaña a la barra de vida. Sale de un render de
Cycles sobre `CH_Astronaut.blend`, no de una captura del visor.

| Asset | Qué es |
|---|---|
| `UI/Portraits/T_UI_PortraitAstronaut` | 1024², con fondo; es la que usa el HUD |
| `UI/Portraits/T_UI_PortraitAstronaut_Alpha` | el mismo con alfa, para componer el fondo en UMG |
| `Art/Previews/Portrait_Astronaut*.png` | los PNG de origen |

Las dos entran con `TC_EDITOR_ICON`, `TMGS_NO_MIPMAPS` y `NeverStream`: una
textura de interfaz no quiere mipmaps, que es lo que la emborrona al escalarla.

**El montaje vive en su propia colección `PORTRAIT`, y no toca el rig que ya
había.** El archivo tiene un rig de cuerpo entero (`KEY`, `FILL`, `RIM`, `KICK`,
`TOP`, cámara `CAM`, mundo `W-studio`) que sigue intacto. El retrato añade los
suyos y nada más:

| Objeto | Para qué |
|---|---|
| `CAM-portrait` | 85 mm a 1,58 m, encuadre de casco y pecho |
| `P_KEY` / `P_FILL` | clave y relleno frontales |
| `P_RIM` / `P_RIM2` | dos contraluces que recortan el casco del fondo |
| `P_FACE` | luz **dentro del casco**: sin ella la cara no se lee tras el visor |
| `P_TARGET` | el objetivo al que apuntan todos |
| `P_BACKDROP` | el telón de espacio (ver abajo) |
| `W-portrait` | mundo propio, degradado esférico; da el reflejo oscuro del visor |

Tras renderizar se devolvió todo a `W-studio`, `CAM` y 520×760, y la colección
`PORTRAIT` quedó oculta. Para repetir el retrato hay que volver a activarla:
poner `scene.camera = CAM-portrait`, `scene.world = W-portrait`, apagar las
luces sin prefijo `P_` y encender las que lo llevan, y mostrar `P_BACKDROP`.

### Dónde se usa: el HUD ya tenía el hueco

`WBP_CharacterHUD` no hubo que construirlo; ya existía con esta forma:

```
RootCanvas (CanvasPanel)
└ HudBox (HorizontalBox)      anclado arriba a la izquierda
  ├ Retrato (Image)           88×88
  └ Datos (VerticalBox)
    ├ NombreText             "Matteo Amstrong"
    ├ VidaBarra (ProgressBar) relleno azul (0, 0.5, 1)
    └ VidaText               "100 / 100"
```

El trabajo fue cambiar el `ResourceObject` del pincel de `Retrato`, que apuntaba
a `T_Matteo_Retrato`, por `T_UI_PortraitAstronaut`. **`T_Matteo_Retrato` se queda
sin usar**: borrarla cuando se confirme que nadie más la referencia.

**El encuadre del retrato lo manda el tamaño del HUD, no el gusto.** El primer
render era un busto de casco y pecho, que a 1024 px se ve muy bien y a los
**88×88 reales del HUD no se lee**: queda todo casco y la cara desaparece. Se
reencuadró cerrado sobre la cabeza (cámara de 1,58 m a **1,08 m**, cobertura de
1,16 m a **0,94 m**) y entonces sí se reconoce al personaje a tamaño real.

La lección general: **un retrato de interfaz se juzga al tamaño al que se pinta,
no en el render a pantalla completa.** Se comprueba con
`ExportWidgetPreviewToPNG`, que saca el HUD tal cual queda.

Para leer y tocar UMG por MCP hacen falta dos toolsets que no son el de
Blueprints: `UMGEditor.WidgetBlueprintEditorSubsystem` (`GetWidgets`,
`CompileWidgetBlueprint`, `ExportWidgetPreviewToPNG`) y
`WidgetStaticAnalysisToolset` (`DescribeWidget`, que da las propiedades
exportadas de cada widget). La propiedad `widget_tree` **no está expuesta** en
`WidgetBlueprint` desde Python; a un widget suelto se llega con
`unreal.load_object(None, '<paquete>:WidgetTree.<Nombre>')`.

### El fondo sale del skybox del proyecto

No es un degradado inventado: es una cara del cubemap `SKYGALAXY_*.exr` que ya
estaba en `Content/SpaceMount/Contenido planetas pruebas/skybox/sky_Box/`.

**No hizo falta convertirlo a equirectangular.** Con 85 mm la cámara abarca unos
25°, y una cara de cubo cubre 90°, así que basta **un plano con una cara** detrás
del personaje. Se usa `SKYGALAXY_front5`, la que más cúmulo azul tiene; `left2`
está prácticamente vacía.

El telón es decorado puro: lleva `visible_diffuse = False` y
`visible_glossy = False`, así que **no ilumina ni se refleja en el casco**. El
reflejo del visor lo sigue dando `W-portrait`, que es oscuro, como corresponde
al vacío.

Tres ajustes que no son opcionales:

- **El plano mide 1,26 m y la cámara ve 1,16 m.** Al principio lo puse de 3 m y
  sólo entraba un recorte, que ampliado a pantalla era una mancha. Cuanto más
  ajustado el plano al encuadre, más detalle del skybox por píxel.
- **Saturación a 0,55.** El magenta del skybox a tope compite con el HUD.
- **Intensidad de emisión ×7,5**, porque el EXR es oscuro: luminancia media 0,05.

### Cuatro fallos del fondo, los cuatro mudos

Ninguno dio error; todos devolvieron una imagen plausible y equivocada. Por eso
conviene conocerlos:

| Síntoma | Causa |
|---|---|
| Fondo de color liso, sin estrellas | **El plano no tenía UVs.** `bmesh.ops.create_grid` no las genera, así que la textura se muestreaba en un punto. Se arregla con `TexCoord > Generated` al nodo de imagen |
| El viñeteado no hacía nada (1er intento) | El `Factor` del nodo `Mix` en modo RGBA **no es el índice 0** sino el 1; puse el 0 y el real se quedó en 0,5 |
| El viñeteado no hacía nada (2º intento) | El `Location` del `Mapping` **suma**, no centra: con +0,5 las coordenadas iban de 0,5 a 2,2 y la distancia al origen nunca llegaba a cero. Hay que poner `-escala/2` |
| El viñeteado salía invertido | La rampa al revés: poco `Fac` es el **borde**, así que el primer elemento tiene que ser el oscuro |

La moraleja repetida: en nodos, **comprobar que el valor varía** antes de dar el
efecto por puesto. Un degradado que devuelve 0 en todas partes se ve igual que
no tener degradado.

### Tres cosas que costaron y conviene no repetir

**Las luces de área apuntaban justo al revés.** Los primeros renders salieron en
silueta negra y parecía falta de potencia; multiplicar por cinco no cambió nada.
La causa era la fórmula con que las orienté: el producto escalar entre su
dirección y la del objetivo era **exactamente −1**, o sea 180°. Como un *area
light* sólo emite por una cara, no llegaba nada; lo único que iluminaba era la
luz puntual de dentro del casco, que es omnidireccional.

La lección es que **orientar luces a mano con `atan2` es pedir el fallo**: un
signo cambiado no da error, da una escena negra. Ahora todas llevan una
restricción `TRACK_TO` sobre `P_TARGET` y es Blender quien calcula el ángulo.
Se comprueba con el producto escalar, que ahora vale 1.

**El visor reflejaba dos rectángulos blancos**, uno encima de la cara. Eran la
clave y el relleno vistos como reflejo. Se quita con `visible_glossy = False` en
esas dos, que les deja iluminar pero no salir en los reflejos. Los contraluces
sí lo conservan: son los que dibujan el canto del casco.

**El `look` de AgX no se llama «Medium Contrast».** En Blender 5.3 los válidos
son `AgX - Base Contrast`, `AgX - Medium High Contrast` y demás; el que se usa
aquí es **Medium High Contrast**.

## Cabos sueltos conocidos

- ~~`T_Matteo_Retrato` se quedó sin usar.~~ **Resuelto**: ya no existe. Texto viejo: Era la textura que pintaba el
  `Retrato` del HUD antes del render nuevo. Borrarla cuando se confirme que no
  la referencia nadie.
- **El retrato es una imagen fija.** No cambia con el daño ni con el casco
  puesto o quitado. Si se quiere que reaccione, hace falta o varias texturas o
  un `SceneCaptureComponent2D` pintando al personaje en vivo.
- **El BlendSpace no se ha ajustado jugando.** Las muestras estan en 0, 105 y
  300 por medicion de la zancada, pero nadie ha comprobado en PIE que la
  transicion de andar a correr caiga donde apetece, ni que 300 cm/s se sienta
  bien como velocidad maxima.
- **Queda un 2x de patinaje a velocidad maxima.** El clip de correr representa
  146 cm/s y `MaxWalkSpeed` esta en 300. Se asumio a proposito; si molesta, la
  salida es `Axis To Scale Animation` o rehacer las zancadas mas largas.
- **El despegue no tiene anticipacion.** `A_JumpStart` empieza en el impulso
  porque los siete fotogramas de agachada previa de `A_Jump` se reproducian ya
  en el aire. Una agachada de verdad hay que dispararla antes de saltar, desde
  el input, no desde `bIsFalling`.
- **El zoom de apuntar es instantaneo.** El FOV y el brazo de camara saltan de
  golpe al pulsar y al soltar. Suavizarlo pide un Timeline; con Tick lo
  prohiben las reglas del proyecto.
- **La pose de guardia es solo del brazo derecho.** El filtro de rama esta en
  `clavicle_r`, asi que el izquierdo sigue braceando con la locomocion. Con un
  arma a dos manos habra que ampliarlo o hacer locomocion armada.
- **El agarre esta medido pero no jugado.** La posicion del blaster se
  comprobo contra el hueso en pose de referencia y en PIE por numeros; nadie
  ha mirado todavia en primer plano con el personaje andando y apuntando.
- **El casco usa dos materiales, no ocho.** Tornillos, aro y foco comparten el negro
  mate de la carcasa, así que no tienen brillo metálico propio todavía.

- ~~`BPDA_ItemBase` está huérfano.~~ **Resuelto**: borrado con `E_ItemType`, `S_InventorySlot` y `BPI_Interactable`. Texto viejo: Lo creé como espejo en Blueprint mientras el
  módulo C++ no compilaba. Los ítems reales son de la clase C++ `UItemDataAsset`,
  así que ese Blueprint no lo usa nadie. Borrarlo cuando se confirme que no hay
  referencias. Lo mismo vale para `E_ItemType`, `S_InventorySlot` y
  `BPI_Interactable`, espejos de la misma época.
- ~~`L_TestSandbox` sigue con `GlobalGravityZ = -162` escrito a mano.~~
  **Resuelto.** Ver «La gravedad ya sale del cuerpo celeste».
- **La carpeta `Contenido planetas pruebas` lleva espacios en el nombre.** Unreal
  los admite pero da guerra al cocinar y en línea de comandos. Hay además una
  carpeta gemela `Contenido_planetas_pruebas` con las caras del skybox ya
  importadas: conviene unificarlas.
- ~~Los `.exr` del skybox viven dentro de `Content/`.~~ **Resuelto**: están en `Art/Source/Skybox/`. Texto viejo: Por la regla del proyecto,
  el arte fuente va en `Art/Source/`; dentro de `Content/` ocupan sitio sin que
  el motor los use.
- **`8k_earth_clouds` está en las ocho carpetas de planeta**, 89 MB. Es la misma
  imagen ocho veces pero **no el mismo fichero**: ocho hashes distintos. Ver «La
  limpieza: lo que se fue y lo que no».
- **Las texturas de planeta son 8K**, y el motor no lee esa carpeta. Para greybox sobra con 2K o 4K; conviene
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
llama a `MoveSlot` si son el mismo y a `TransferSlotToIndex` si son distintos.

Tampoco hace falta suscribirse al cofre: `RefrescarInventario` termina llamando
a `RefrescarCofre`, y cualquier transferencia hace que la mochila emita
`OnInventoryUpdated`, así que las dos rejillas se repintan juntas.

**Cada caja guarda lo que su tamaño hace creíble.** El taller no puede tener la
misma capacidad que un botiquín:

| Cofre | Casillas | Escala | Semilla | Botín |
|---|---|---|---|---|
| Caja de repuestos | **24** | 0,95 | 1101 | Chatarra 4, Helio-3 6 |
| Caja de suministros | **16** | 0,84 | 0 | cambia cada partida |
| Caja de enfermería | **8** | 0,62 | 2077 | Chatarra 2, Helio-3 7, Placa 3, Celda 2 |

Para esto hubo que cambiar `NumSlots` de `EditDefaultsOnly` a **`EditAnywhere`**:
con `EditDefaultsOnly` la capacidad era de la clase, así que tres cajas del mismo
Blueprint no podían diferir sin crear tres Blueprints para cambiar un número.
Python lo dice claro al intentarlo: *«cannot be edited on instances»*.

**Un cofre vacío sigue abriéndose.** `bHideWhenEmpty` pasó a `false` por defecto:
un cofre también sirve para guardar, así que vaciarlo no puede dejarlo cerrado
para siempre. Queda para montones de botín de un solo uso, que sí conviene que
dejen de ofrecerse al recogerlos. Vacío, el aviso dice «Guardar en {nombre}» en
vez de «Abrir».

**El panel se cierra solo al salir del radio.** El C++ quita el cofre de la lista
de candidatos al salir del overlap, pero no sabe nada de widgets: cerrar el panel
es del Blueprint, igual que abrirlo. `BP_StorageContainer` escucha
`OnComponentEndOverlap` y, solo si el panel abierto es el de **ese** cofre, llama
a `ToggleInventario`. Sin eso el panel se quedaba en pantalla a medio mapa de
distancia.

**El cofre se elige por dónde miras, no por quién está más cerca.**
`GetBestInteractable` usa `GetActorEyesViewPoint` — virtual, y en un peón poseído
devuelve ya la rotación del controlador, que es lo correcto con cámara en tercera
persona, donde el cuerpo mira hacia donde te mueves y no hacia donde apuntas. Un
candidato mirado (coseno ≥ `ViewDotThreshold`, 0,75 ≈ 41° a cada lado) gana a uno
que no lo está aunque esté más lejos; por debajo de `AlwaysReachDistance`
(150 cm) cuenta aunque no lo mires, que es el «o estás pegado a él» de Minecraft.
El radio de la esfera del cofre subió de 220 a **320 cm**.

| Caso probado en PIE | Resultado |
|---|---|
| Capacidad de las tres cajas | **24, 8 y 16** casillas |
| Cofre → mochila | Helio-3 x7 sale del cofre y entra en la mochila |
| Mochila → cofre | Regolito x15 sale de la mochila y entra en el cofre |
| Tirar un Moscovio | Sale a escala **0,60** con `MI_Pickup_Moscovio`, no gris |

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

## Bloque 2 — Vida, curación, arma y enemigos

### Vida y HUD (verificado en PIE)

`UHealthComponent` se engancha a `OnTakeAnyDamage` del actor en su `BeginPlay`,
así que **cualquier actor gana vida con solo añadirle el componente**: no hay
que sobrescribir `TakeDamage` en ninguna clase. El daño entra siempre por
`UGameplayStatics::ApplyPointDamage`, nunca tocando la vida a mano.

Los tipos de daño son **clases** `UDamageType` (`_Laser`, `_Thermal`,
`_AtomicDisintegration`, `_Psychic`, `_Vacuum`), no un enum. Así un escudo
psíquico del capítulo 2 pregunta `IsA(UDamageType_Psychic)` sin que nadie más
cambie.

`WBP_CharacterHUD` muestra el retrato de Matteo sin casco, su nombre y la
barra. Se suscribe a `OnHealthChanged`; no consulta en bucle.

| Caso probado en PIE | Resultado |
|---|---|
| 35 y luego 40 de daño láser | 100 → **65** → **25** |
| 60 de daño | 100 → **40**, barra ámbar |

**El color de la barra se multiplica, no se sustituye.** `SetFillColorAndOpacity`
en ejecución multiplica el tinte del `fill_image` del estilo. Con el estilo en
verde, el rojo del 25% salía marrón sucio. El tinte del estilo tiene que ser
**blanco**.

### Curación (verificado en PIE)

Dos campos en `UItemDataAsset`: `HealFraction` (fracción del **máximo**, no de
lo que falta) y `bConsumeOnUse`. No es una subclase de ítem porque los 22 ítems
ya existen como instancias de `UItemDataAsset` y cambiarles la clase obliga a
recrearlos uno a uno.

| Ítem | Cura | Se gasta |
|---|---|---|
| `DA_KitParches` | 0,5 | sí |
| `DA_BotiquinBRP` | 1,0 | sí |

| Caso probado en PIE | Resultado |
|---|---|
| Kit a 20 de vida | **20 → 70**, quedan 1 de 2 kits |
| Botiquín a 70 | **70 → 100**, 0 botiquines |
| Usar con la vida llena | Devuelve `false`, **no se gasta nada** |

Ese último caso es deliberado: `UseSelectedItem` mide lo que de verdad curó y
solo descuenta la unidad si sirvió de algo.

### Teclas nuevas

| Tecla | Acción |
|---|---|
| **R** | Usar lo que lleves empuñado (`IA_UseItem`) |
| **Clic izquierdo** | Disparar; solo con el arma fuera, o sea apuntando (`IA_Fire`) |
| **Clic derecho** | Apuntar: desenfunda, zoom y cuerpo de frente (`IA_Aim`) |

Las dos con `Started`, no `Triggered`: con `Triggered` una sola pulsación se
comería la pila entera de botiquines.

### Desenfundar y enfundar

`UEquipComponent` escucha `OnHotbarSelectionChanged` y `OnInventoryUpdated` del
inventario y genera el actor que diga `EquipActorClass` del ítem. Es
`TSoftClassPtr<AActor>` y no `AWeaponBase` para que el inventario no tenga que
saber que existen las armas: una linterna o un escáner se montan por el mismo
sitio.

**Elegir la ranura no desenfunda; desenfundar es apuntar.** Antes, poner el
blaster en la barra lo sacaba a la mano, así que el personaje andaba por el
mapa empuñándolo sin venir a cuento y el montaje de desenfundar saltaba cada
vez que pasabas por esa ranura. Ahora hay tres pasos y no dos:

| Paso | Que hace | Quien lo llama |
|---|---|---|
| `Prepare` | genera el actor y lo cuelga de la cadera | `RefreshFromHotbar`, al elegir |
| `TryDraw` | lo pasa a la mano y lanza el montaje | el `Started` de `IA_Aim` |
| `TryHolster` | lo devuelve a la cadera | el `Completed` de `IA_Aim` |

`HasEquippable()` dice si hay algo preparado, este fuera o guardado. `Holster`
solo emite `OnEquippedChanged` **si venia de estar fuera**: sin esa guarda,
cada cambio de ranura disparaba el montaje de guardar sin haber sacado nada.

**Disparar exige el arma fuera**, que es lo que ya hacia `FireEquipped`. El
efecto secundario es el que interesa: como solo se dispara apuntando, y apuntar
ya pone el cuerpo de cara a la camara, **se pudo quitar el giro de yaw que
`IA_Fire` hacia a mano**. Ese giro instantaneo era el tiron raro que se veia al
disparar andando de lado.

| Caso probado en PIE | Resultado |
|---|---|
| Elegir la ranura de la pistola | `HasEquippable` cierto, `IsDrawn` **falso** |
| Disparar con ella enfundada | `FireEquipped` devuelve **false** |
| `TryDraw` | cierto, y queda desenfundada |

**Se engancha al hueso, no a un socket.** `SkeletalMeshSocket` tiene
`SocketName` y `BoneName` de **solo lectura en Python**, así que no se pueden
crear sockets por MCP. `AttachToComponent` acepta igual un nombre de hueso, así
que `HandSocketName` es `hand_r` y `HolsterSocketName` es `thigh_r`.

El acople usa **`SnapToTargetNotIncludingScale`**. Es la lección del casco: con
`SnapToTarget` a secas el arma hereda la escala del socket y sale cien veces
más grande.

**Un fallo que costó encontrar:** `HandleInventoryUpdated` solo miraba el caso
«ya no tengo lo que llevaba». Recoger un arma con esa ranura **ya elegida** no
cambia el número de ranura, así que no saltaba `OnHotbarSelectionChanged` y el
arma no salía a la mano hasta cambiar de ranura y volver. Ahora llama también a
`RefreshFromHotbar`, que no hace nada si ya está puesto lo correcto.

### El puño en la culata, no en el cuerpo del arma

El arma se sostenía por el medio: el cañón apuntaba bien pero no se veía culata
por debajo del puño. Medido en espacio del hueso `hand_r`, con el arma a su
escala de juego:

| | Antes | Ahora |
|---|---|---|
| Culata por debajo de la muñeca | 5,18 cm | **9,37 cm** |
| Cuerpo por encima | 12,79 cm | **8,60 cm** |

La corrección es **una sola coordenada**: la X de `HandGripTransform`, de
−0,0215 a **+0,0205**. El +X del hueso es el canto opuesto al pulgar, por donde
baja el mango, así que sumar ahí baja el arma dentro del puño.

**El signo se midió, no se dedujo.** La conversión de ejes Blender→Unreal para
un vector *local de hueso* no es la de siempre, así que en vez de razonarla se
probaron los tres valores (`0`, `+0,042`, `−0,042`) calculando en el editor la
proyección de la caja del arma sobre el eje del mango. `+0,042` subía la culata
a 9,38 y `−0,042` la dejaba en 0,98: el signo quedó claro sin discutirlo.

Recordatorio: **la posición del agarre va en décimas**, porque los huesos de
este esqueleto llevan escala 100 en la pose de referencia. 0,042 son 4,2 cm.

### La animación de desenfundar

`A_Astronaut_Draw` y `A_Astronaut_Holster` (15 fotogramas, 0,625 s) se
generaron en Blender para este personaje; no son del maniquí. Viven en
`Animations/Weapon/` con sus montajes `AM_Astronaut_Draw` y `_Holster`.

**Las poses no se escribieron a ojo: se resolvieron.** Se fijan cinco
posiciones de muñeca en el mundo y un descenso por coordenadas busca los
ángulos de clavícula, hombro y codo que las alcanzan. Las cinco caen a **menos
de 2,5 mm** del objetivo:

| Fotograma | Qué es | Muñeca (m) | Error |
|---|---|---|---|
| 1 | en la funda, junto a la cadera | (−0,20, 0,03, 0,88) | 1,5 mm |
| 4 | sale | (−0,24, −0,04, 0,97) | 1,6 mm |
| 9 | sube | (−0,26, −0,20, 1,12) | 2,2 mm |
| 13 | pasada, por encima de la guardia | (−0,13, −0,34, 1,27) | 2,2 mm |
| 16 | guardia | (−0,14, −0,31, 1,20) | 2,1 mm |

El fotograma 13 se pasa de la guardia a propósito: sin esa pasada el desenfunde
se ve blando.

**El coste iba en metros y la penalización se lo comía.** La primera versión
medía la distancia en metros al cuadrado (0,04) contra una penalización de
ángulos que sumaba 0,12: mandaba la penalización y el brazo apenas se movía
(errores de 11 a 22 cm). En centímetros la distancia vale 400 y manda ella.

**Enfundar es el mismo recorrido al revés**, sin la pasada. Si cambia la pose
de guardia, las dos cambian juntas.

### La mezcla por hueso

El montaje suena en el slot **`UpperBody`**, y el `AnimGraph` lleva un
`LayeredBoneBlend` con filtro de rama en **`clavicle_r`**. Sin eso, un montaje
de 0,6 s en `DefaultSlot` dejaría las piernas clavadas en la pose de reposo
mientras desenfundas andando.

**La pose va cacheada.** Una salida de pose solo alimenta una entrada, y la
locomoción hace falta dos veces: como base de la mezcla y como fuente del slot.
De ahí el `SaveCachedPose` / `UseCachedPose`.

El `AnimGraph` **no se puede tocar con el DSL de Blueprint** (`[unsupported-graph]`);
hay un `AnimBlueprintToolset.AnimBlueprintDslToolset` aparte, con entradas
`(animgraph ...)` y `(statemachine ...)`.

### Disparo, enemigos y botín (verificado en PIE)

`AWeaponBase` traza desde `GetActorEyesViewPoint` del que dispara —virtual, y
en un peón poseído devuelve ya la rotación del controlador, que es lo correcto
con cámara en tercera persona—. `BP_Weapon_Blaster` usa `SM_Blaster` a escala
0,55, que lo deja en 22 cm.

`AEnemyBase` es un `ACharacter` con `UHealthComponent` y `LootTable`, y pone
`ECC_Visibility` a **bloquear** en cápsula y malla para que el trazo del láser
le dé. Suelta el botín **antes** de tocar el cadáver, porque después la
transformada ya no sirve.

| Caso probado en PIE | Resultado |
|---|---|
| Tres disparos a un dummy de 60 | **60 → 35 → 10 → 0**, 25 por tiro |
| Al morir | Pickups en el mapa **21 → 24** |
| Recoger la pistola con esa ranura elegida | Sale a la mano sola |
| Cambiar de ranura | Se enfunda, el montaje de guardar suena |

### Dos fallos que la prueba del usuario destapo

**El arma no se podia conseguir jugando.** Todo lo del bloque 2 lo habia
probado dandome la pistola con `AddItem` desde Python. En `L_TestSandbox` hay
21 pickups y **ninguno era la pistola**; ningun cofre ni enemigo la suelta.
Sin arma no hay nada que desenfundar ni que disparar, y eso es exactamente lo
que se veia al jugar. Ahora hay tres pickups delante del punto de aparicion:
pistola x1 en (180, 0), botiquin x2 en (180, 110) y kit x3 en (180, -110).

**Regla: una funcionalidad nueva no esta probada hasta que se puede alcanzar
jugando.** Darse el objeto por codigo prueba el sistema, no el juego.

**El casco salia al uno por ciento.** `HelmetSocket` devuelve escala de mundo
**100**, asi que ninguna regla de escala acierta sola: `SnapToTarget` lo deja
cien veces mas grande y `KeepWorld` lo deja a 0,01. Ahora se acopla con las
tres reglas en `SnapToTarget` y justo despues se llama a `SetWorldScale3D` con
(1,1,1), que no depende de cuanto valga la escala del socket.

### El blaster en la mano: medido en Blender, no ajustado a ojo

El arma salia metida dentro del puno, con los dedos atravesandola. La causa no
era la escala: era que el acople deja el **origen de la malla** en el hueso, y
el origen del blaster no esta en la empunadura.

La correccion vive en `AWeaponBase::HandGripTransform`, que
`UEquipComponent::Equip` aplica justo despues del `AttachToComponent`. Va en el
arma y no en el componente porque **cada arma se agarra distinto**; el
componente solo la aplica. La escala se deja fuera a proposito: la lleva la
malla, y mezclarla aqui repetiria el lio del casco.

**Los numeros salen de Blender.** Se importo el FBX del blaster sobre
`CH_Astronaut.blend` y se coloco contra el hueso `hand_r`, con renders para
comprobarlo. Dos cosas que se midieron en vez de suponerlas:

| Que | Como se midio | Resultado |
|---|---|---|
| Que extremo es el canon | el alto en Z de cada extremo del eje largo | la empunadura es la que baja a −8,1 cm: canon en **−Y de Unreal** |
| Hacia donde mira la palma | el pulgar respecto al hueso, `−(Y × t)` | **−Z del hueso** |

**El mango cruza el puno; no va paralelo al canon.** El primer intento alineo
el arma eje a eje con el hueso y la dejo plana sobre los dedos. Los cuatro
dedos se **apilan a lo largo de la empunadura**, asi que el mango va por el eje
de **anchura** de la mano (+X del hueso, el lado contrario al pulgar) y el
canon por donde apuntan los nudillos (+Y). Son 90 grados sobre el eje del
hueso.

La conversion Blender→Unreal no se adivino: se calcula la transformada del arma
en espacio de componente (espejo en Y, metros a centimetros) y se compone con
la **pose de referencia real** del hueso leida en Unreal
(`get_socket_transform('hand_r', RTS_COMPONENT)`). Comprobado recomponiendo:

| Comprobacion | Resultado |
|---|---|
| Error de posicion al recomponer | **0,0 cm** |
| Error de direccion del canon | **0,012°** |
| Distancia del arma al hueso en PIE | **15,65 cm** |
| Escala de mundo en PIE | **0,55** (21,9 cm de largo) |

**Ojo: los huesos de este esqueleto llevan escala 100 en la pose de
referencia.** Por eso la posicion del agarre se escribe en decimas
(`−0,021 / −0,148 / 0,046`) y no en centimetros: el padre la multiplica por
cien. Es la misma rareza que hacia salir el casco al uno por ciento, y conviene
reconocerla antes de pensar que un numero esta mal.

### El disparo sale del canon y va exactamente a la cruz

`AWeaponBase::Fire` hace **dos trazos y hacen falta los dos**:

1. Desde la **camara** del que dispara: decide **adonde** apuntas, porque la
   mira esta en el centro de la pantalla.
2. Desde `GetMuzzleLocation()` hacia ese punto: es el disparo de verdad, y es
   el que se dibuja.

Con un solo trazo desde los ojos el laser nacia en la cara del personaje.

**El primer trazo salia de los ojos del peon y por eso el disparo caia al lado
de la cruz.** `GetActorEyesViewPoint` devuelve la cabeza del personaje; con
camara en tercera persona el observador esta cuatro metros mas atras, asi que
ese rayo **no pasa por el centro de la pantalla**. En el video de la partida se
veia claro: el laser moria un poco por debajo de la cruz. Ahora `GetAimLine`
pregunta al controlador con `GetPlayerViewPoint`, que en un `APlayerController`
devuelve el punto de vista del `CameraManager`. Una IA sin camara sigue
apuntando desde sus ojos, que para ella es lo correcto.

Medido en PIE, con el enemigo colocado **sobre el propio rayo de la camara**
para que quede bajo la cruz por construccion:

| Comprobacion | Resultado |
|---|---|
| Desvio del blanco respecto al centro de pantalla | **0 px** en horizontal, 19 en vertical |
| Tres disparos a un dummy de 60 | **60 → 35 → 10 → 0** |

`GetMuzzleLocation()` usa el socket `MuzzleSocketName` si la malla lo trae y si
no un `MuzzleOffset` en coordenadas locales. Hace falta el offset porque **los
sockets de una StaticMesh no se pueden crear desde Python**, y el blaster llego
sin ninguno. En `BP_Weapon_Blaster` vale `(−7,77, −19,8, 6,4)`: el extremo −Y,
a media anchura y a la altura del tubo.

### Apuntar: clic derecho

| Tecla | Accion |
|---|---|
| **Clic derecho** | Apuntar: zoom y cuerpo bloqueado a la camara (`IA_Aim`) |

**Apuntar es lo que desenfunda.** El `Started` llama a `TryDraw()` y solo
aplica el zoom si despues `IsDrawn()` es cierto, asi que con las manos vacias
el boton no hace nada. El `Completed` devuelve la camara **sin guarda** y luego
llama a `TryHolster()`: tiene que deshacer el zoom aunque el arma ya no este.

Mientras se mantiene: `bUseControllerRotationYaw` a cierto,
`bOrientRotationToMovement` a falso, brazo de camara de **400 a 220**, FOV de
**90 a 65** y `SocketOffset` a `(0, 50, 30)`. Al soltar se devuelve todo.

**El encuadre se corrigio mirando el video, no de oido.** La primera version
(brazo 170, offset 55, FOV 60) acercaba tanto que el personaje se salia del
cuadro por la izquierda y en algun fotograma la camara acababa **dentro** de la
malla: pantalla gris entera. A 220 cm con FOV 65 el semiancho del cuadro es
140 cm, asi que un desplazamiento lateral de 50 deja al personaje a un 36% del
centro: en el tercio izquierdo, como en la referencia que paso el usuario, con
el arma a la vista.

**Disparar tambien pone el cuerpo de frente.** `IA_Fire` gira el actor al yaw
del controlador antes de llamar a `FireEquipped`. Solo el yaw: meter el pitch
de la camara tumbaria al personaje.

El zoom es **instantaneo**, no interpolado. Para greybox vale; suavizarlo pide
un Timeline o un Tick, y la regla del proyecto prohibe Tick para logica.

### La pose de guardia

`A_Astronaut_Aim` (24 fotogramas) es la pose de guardia ya resuelta —el
fotograma 16 de `A_Draw`— mas una respiracion en seno sobre `upperarm_r` y
`lowerarm_r`. Como el casco, el seno **cierra por construccion**: el salto al
cerrar iguala al de un paso normal.

**La muneca salia girada 56 grados y el canyon miraba al suelo.** El brazo lo
resuelve un descenso por coordenadas que solo persigue **donde** cae la muneca;
su **orientacion** quedaba en lo que saliera. Como el canyon del blaster va por
el eje +Y del hueso `hand_r` y el mango por el +X, con la muneca suelta el arma
apuntaba 55,9° fuera del frente del personaje. Ahora la pose de guardia fija la
matriz del hueso a mano —X = (0,0,−1), Y = (0,−1,0), Z = (−1,0,0)— y se clava
esa clave en los fotogramas en que el arma ya esta fuera:

| | Antes | Ahora |
|---|---|---|
| Canyon fuera del frente, `A_Draw` f.16 | **55,9°** | **0,0°** |
| Canyon fuera del frente, `A_Aim` | — | 1,2° (la respiracion) |

**El brazo estaba pegado al pecho.** El hombro derecho esta en
`(−0,19, 0, 1,38)` y la guardia vieja dejaba la muneca a **0,367 m** de el, con
0,52 m de brazo disponible: el codo casi cerrado y el arma contra el torso. Los
dos objetivos finales se alejaron hasta **0,455 m**, que deja el codo
flexionado pero el arma por delante del cuerpo.

| Fotograma | Muneca (m) | Brazo desde el hombro | Error |
|---|---|---|---|
| 13, pasada | (−0,24, −0,47, 1,30) | 0,481 m | 1,6 mm |
| 16, guardia | (−0,25, −0,43, 1,25) | 0,455 m | 1,6 mm |

Como `A_Holster` se construye invirtiendo la secuencia de `A_Draw` y `A_Aim`
nace del fotograma 16, **las tres cambian juntas** y no pueden divergir.

**No hay montaje para la guardia.** Se intento y `AnimMontage` no deja montarlo
desde Python: `composite_sections` no esta expuesto, `sequence_length` es de
solo lectura y `AnimSegment` no tiene `loop_count`. La salida es
`PlaySlotAnimationAsDynamicMontage`, que acepta la secuencia directamente, el
slot y un numero de repeticiones; se le pasan 9999, que son dos horas y media.

Se dispara desde `OnMontageEnded` del `AnimInstance`, y **no hace falta mirar
que montaje acabo**: si acabo sin interrupcion y `IsDrawn()` es cierto, solo
puede ser el de desenfundar. Al enfundar, `IsDrawn()` ya es falso.

### Dos trampas al reexportar animaciones

**Una accion sin usuario falso desaparece al guardar.** `A_Aim` se genero, se
exporto bien y al volver a abrir el `.blend` **no estaba**: el script deja el
armature con `animation_data.action = None` al terminar, la accion se queda a
cero usuarios y Blender la purga en el guardado. Hay que poner
`use_fake_user = True` en cada accion nueva.

**El FBX tiene que llamarse como el asset.** El import nombra la secuencia a
partir del fichero: `A_Draw.fbx` creo un `A_Draw` nuevo al lado del
`A_Astronaut_Draw` que ya existia, y los montajes y el AnimBP siguieron
apuntando al viejo. Exportando como `A_Astronaut_Draw.fbx` con
`replace_existing`, la secuencia se sustituye en su sitio y **las referencias
se conservan**.

**Sin ffmpeg, Blender sirve para ver un video.** Para mirar la grabacion de la
partida no hizo falta instalar nada: se carga el `.mp4` como tira en el
secuenciador (`scene.sequence_editor.strips.new_movie`) y se renderizan
fotogramas sueltos a PNG. Ojo con `se.strips` en Blender 5.x: `se.sequences` ya
no existe, y `getattr(se, 'strips', None) or se.sequences` falla porque la
coleccion vacia es falsa.

### El mapa de arranque ya es el sandbox

`EditorStartupMap` y `GameDefaultMap` apuntan a `L_TestSandbox`. Estaban en
`Lvl_ThirdPerson`, y en esta misma tanda una prueba de PIE corrio en el mapa
equivocado antes de que la captura lo delatara.

### Lo que le falta al bloque 2

- **La guardia es solo del brazo derecho.** El filtro de rama esta en
  `clavicle_r`, asi que el izquierdo sigue braceando con la locomocion. Con un
  arma a dos manos habra que ampliarlo o hacer locomocion armada.
- **La mano nunca cierra del todo.** El rig solo tiene un nudillo por dedo
  (`middle_01_r`, `thumb_01_r`), asi que el arma se apoya en una mano abierta.
  Cerrar los dedos pide huesos nuevos en el esqueleto.
- **El blaster esta a escala 0,9, no 0,55.** Son 35,8 cm de largo: mas un fusil
  corto que una pistola. El agarre ya esta medido a esa escala, pero si se baja
  habra que volver a medir la culata.
- **El enemigo no se mueve ni reacciona.** `BP_Enemy_Dummy` es un blanco: sin
  IA, sin animación, sin aviso al recibir daño.
- **No hay efecto ninguno al disparar.** Solo la línea de depuración de
  `DrawDebugLine`; ni destello, ni sonido, ni impacto.
- **`UEquipComponent` guarda un solo actor.** Cambiar entre dos armas destruye
  y vuelve a generar en vez de tener las dos puestas.

## El estilo de la UI

Hasta ahora cada panel era un `Border` de **color liso sin textura**: rectángulos
planos, sin canto ni marco. Y cada uno con su propio azul oscuro escrito a ojo —
`0.02/0.03/0.06`, `0.045/0.05/0.075`, `0.04/0.05/0.07`—, tres tonos distintos sin
motivo. La tipografía tampoco tenía jerarquía: el título del panel a 11 y la
cantidad de la casilla también a 11, el nombre del ítem a 6.

### Las cuatro texturas de marco

Viven en `Content/SpaceMount/UI/Style/`, generadas por script, no dibujadas:
`Art/Source/UI/` guarda los PNG y el generador es Python de Blender, porque es el
único intérprete disponible fuera de Unreal.

| Textura | Tamaño | Para qué |
|---|---|---|
| `T_UI_Panel` | 64² | mochila, cofre y barra rápida |
| `T_UI_Slot` | 32² | la casilla |
| `T_UI_BarBg` / `T_UI_BarFill` | 24² | la barra de vida |

Todas se dibujan como **`Box` con `margin` 0,25**, es decir 9 slices: el marco se
estira sin deformar la esquina. Por eso llevan `TA_CLAMP` en los dos ejes — sin
eso el borde se repite y aparecen costuras.

**El corte de esquina es de 8 px sobre 64.** El primer intento usó 12 y el panel
leía como un octógono. Con 9 slices la esquina se dibuja a tamaño fijo (`margin ×
tamaño` = 16 px), así que un chaflán de 8 es un canto sci-fi discreto en un panel
de 300 px, y uno de 12 se come la esquina entera.

**Dos texturas llevan el color horneado y dos son neutras, y la diferencia
importa.** `brush_color` del `Border` **multiplica** el brush:

- `T_UI_Panel` trae su color dentro (interior `0.027/0.035/0.059` al 93%, borde
  acero-cian `0.188/0.404/0.498`) y el panel va con tinte **blanco**. Cambiar la
  paleta es regenerar la textura, que es un script.
- `T_UI_Slot` es **gris neutro** —interior 0,30, borde 1,0— precisamente para que
  el `ColorDeTipo` que ya existía la siga tiñendo. La casilla queda oscura con el
  canto del color de su familia, y no hubo que tocar el Blueprint.

Es la misma lección que la barra de vida: con el estilo tintado, el color que se
pone en ejecución sale multiplicado y nunca es el que se pidió.

### La escala tipográfica

| Qué | Antes | Ahora |
|---|---|---|
| Título de panel | 11 | **13**, con tracking 180 |
| Nombre del ítem en la casilla | 6 | **8** |
| Cantidad | 11 | **12** |
| Aviso de interacción | 15 | **16** |
| Vida | 11 | **12** |

**Todo el texto lleva ahora contorno de 1 px** (`outline_size`, negro al 85%).
Estaba a 0 en los nueve bloques de texto: sobre el terreno lunar, que es claro,
el texto blanco se perdía. El contorno es lo que hace que la UI se lea sobre
cualquier fondo sin tener que oscurecer el panel.

La separación de las rejillas sube de **1 a 3 px**: con 1 las casillas se tocaban
y la rejilla leía como un bloque, no como casillas.

### Lo que falta en la UI

- **No hay estado de hover ni de pulsación.** Solo marcada (borde amarillo) o no.
- **El panel no tiene barra de título ni botón de cerrar**; se cierra con E.
- Nada de esto se ha visto en PIE: la vista previa del widget no es una partida.

### Editar widgets con el editor en PIE: los cambios se evaporan

`save_asset` sobre `WBP_InventorySlot` devolvía `false` una y otra vez mientras
había una partida en marcha, y `CompileWidgetBlueprint` lo dice sin rodeos:
*«Not supported during PIE»*.

Lo caro vino después. Al cerrarse el diálogo modal que tenía el editor abierto,
el asset **se recargó de disco** y se llevó por delante los cambios que estaban
solo en memoria: el brush volvió a `null` y la fuente a 6. El guardado posterior
tuvo éxito, pero guardó el estado revertido.

**Regla: antes de tocar widgets por MCP, salir de PIE**; y después de guardar,
**releer la propiedad del asset** en vez de fiarse de que `save` devuelva `true`.
Un `true` solo dice que se escribió algo, no que se escribiera lo que querías.

## Los iconos de los ítems

Los 23 ítems ya tienen `Icon` relleno. **Son 23, no 22**: cuatro artefactos, seis
consumibles, ocho recursos, cuatro herramientas y un arma. El recuento viejo de
este documento estaba mal.

### No se pudieron renderizar: hubo que dibujarlos

La vía obvia era sacar una miniatura de la malla de cada ítem. No existe:
**`WorldMesh` está vacío en 22 de los 23**, solo la pistola tiene malla. Los
pickups del mapa son cubos con material, no modelos. Así que no hay nada que
renderizar y los iconos son dibujo vectorial generado por script.

`Art/Source/UI/Icons/` guarda los PNG y el generador. Cada glifo se compone con
funciones de distancia —círculo, caja rotada, segmento, polígono convexo,
anillo— sobre una rejilla, se rasteriza a **512² y se baja a 128²**, que es el
antialias. Van en blanco roto con alfa, sin color: el color ya lo pone el borde
de la casilla según la familia, y veintitrés decisiones de color más habrían
peleado con eso.

### El fallo que dejó seis iconos en blanco

Los detalles interiores se dibujaron **uniendo** la línea a la silueta, y una
unión es el mínimo de las dos distancias: dentro de una forma rellena la
distancia ya es negativa, así que la línea no cambia nada. Resultado: el
botiquín salió como un rectángulo liso sin cruz, la placa de circuito sin
pistas, la ración sin franjas, el helio sin anillo, y el cristal de silicio y el
fragmento alienígena **idénticos entre sí**.

**El detalle interior se resta, no se suma.** `SUB(silueta, detalle)` lo talla
como un hueco y entonces sí se ve. Es la misma trampa que el viñeteado del
retrato: el resultado era plausible y equivocado, y no dio ningún error.

Tres más —pistola, multiherramienta y cortador— no leían a tamaño pequeño y se
rehicieron con la silueta entera en vez de con piezas sueltas.

### Cómo llegan a la casilla

La casilla los pinta en un `IconoImg` —un `Image` dentro del `SlotStack`, por
debajo de las etiquetas, con relleno 7/9/7/11 y alfa 0,82— que `Rellenar`
enciende o colapsa según lo que reciba.

**`Icon` es `TSoftObjectPtr<UTexture2D>`** (`ItemDataAsset.h:58`), así que no se
puede enchufar al pincel tal cual: el grafo lo resuelve con
`KismetSystemLibrary.LoadAsset_Blocking` y castea el `Object` que devuelve. La
carga es **síncrona a propósito**: la casilla se repinta en ese fotograma, no un
rato después.

Hizo falta un parámetro nuevo en `Rellenar`, porque el evento recibía nombre,
cantidad, índice, ocupada y tipo pero **no el ítem**. Ahora recibe también
`Item`, y lo pasan los **tres** llamadores —`RefrescarInventario`,
`RefrescarBarra` y `RefrescarCofre`—, que ya tenían el dato a mano en el `_item`
del `break InventorySlot`. La casilla vacía sigue recibiendo `null` y colapsa el
icono.

**Añadir un parámetro no rompe a quien ya llama:** los tres pasaron a mandar
`null` en el pin nuevo por sí solos, así que el inventario siguió funcionando
entre el paso uno y el dos. Eso permitió hacerlo por partes sin riesgo.

Todo compila `BS_UP_TO_DATE`, pero **no se ha visto en partida**: que el grafo
sea correcto no dice que el icono se vea bien a 64×44 junto al nombre y la
cantidad.

### Una edición de grafo no se guarda sola

`BlueprintDslToolset.Edit` modifica el Blueprint en memoria y devuelve una
revisión nueva, pero **no escribe el paquete en disco**. Si el editor se cierra
o se cae antes de guardar, el cambio se pierde entero aunque la edición dijera
que fue bien.

Pasó dos veces en la misma tanda, por dos motivos distintos y los dos reales:
primero un diálogo modal que recargó el asset desde disco, y después una caída
del editor. **Guardar justo después de cada `Edit`**, no al final del bloque.

El editor cayó dos veces a los pocos minutos de arrancar, una lanzado desde una
tarea de fondo y otra con `Start-Process`, así que no era el proceso que lo
lanzaba. En `Saved/Crashes/` hay un *ensure* de
`InvocationList[CurFunctionIndex] != InDelegate` con pila de Blueprint, que
apunta a los recompilados de widgets, pero no está confirmado como la causa.

## IA enemiga, sobrecalentamiento y medidor de calor (verificado en PIE)

### El enemigo te ve, te encara, te dispara y patrulla

`AEnemyAIController` lleva percepción de vista y dos temporizadores: uno para
disparar y otro para elegir el siguiente punto de patrulla. Los números de
tacto no viven en C++ sino en `BP_EnemyAI_Dummy`, para poder ajustarlos sin
recompilar:

| Qué | Valor |
|---|---|
| Radio de vista | 1500 cm |
| Radio al que te pierde | 1900 cm |
| Ángulo de visión | 70° |
| Tiempo de reacción | 1,0 s |
| Entre disparos | 1,8 s |
| Radio de patrulla | 1400 cm |

**Este controlador sí tiene `Tick`, y hace falta.** El giro hacia el foco lo
calcula `AAIController::Tick`; apagarlo deja al enemigo disparándote de
espaldas. La regla del proyecto prohíbe `Tick` para inventario, daño y crafteo;
girar la cabeza es justo para lo que está, y además lo lleva el motor. Los
disparos siguen yendo por temporizador.

**Sin `bDetectNeutrals` el jugador no se ve NUNCA.** No hay equipos montados, así
que todo el mundo es neutral y el filtro de serie solo deja pasar enemigos. Es
el fallo clásico de la percepción y no da ningún aviso.

### Cuatro fallos que la prueba destapó, los cuatro mudos

**El jugador era inmune al láser enemigo.** El perfil `Pawn` de la cápsula
IGNORA el canal de visibilidad —es lo que evita que la cámara choque contigo—,
así que el trazo del enemigo le atravesaba. Lo arregla `UHealthComponent`:
en su `BeginPlay` pone la raíz y la malla esquelética del dueño a **bloquear**
`ECC_Visibility`. Va ahí y no en cada clase porque es la misma regla para
todos: **lo que se puede matar tiene que poder recibir un disparo.** Solo la
raíz y la malla, no todo lo que cuelgue del actor: poner a bloquear una esfera
de detección la convertiría en pared para el láser.

**El sentido de vista conservaba los valores del constructor.**
`ConfigureSense` se llama en el constructor, así que se queda con lo que
tuvieran los miembros **entonces**. Un Blueprint hijo que cambie `SightRadius`
no lo toca: medido en PIE, el CDO decía 1500/1900 y el sentido seguía en
2200/2800, de modo que el enemigo no te perdía de vista nunca y no volvía a
patrullar. Hay que reconfigurarlo en `BeginPlay`.

**Perder de vista no siempre llega como evento.** Al caducar el estímulo,
`OnTargetPerceptionUpdated` no salta de forma fiable: medido, dos de cada tres
enemigos se quedaron enganchados al jugador a 25 m. `Disparar` comprueba
además la distancia, que es determinista, y suelta el blanco por encima de
`LoseSightRadius`. De paso no dispara sin línea de visión.

**Añadir el volumen de navegación no reconstruye el navmesh.** El
`NavMeshBoundsVolume` y el `RecastNavMesh-Default` existían y aun así ni un
punto del suelo proyectaba: `project_point_to_navigation` devolvía `None` en el
centro del mapa. Hay que lanzar `RebuildNavigation` por consola y guardar.

**Un valor puesto en el CDO por Python se puede perder al volver a guardar el
Blueprint.** `weapon_class` de `BP_Enemy_Dummy` apareció en `None` después de
otro guardado y los enemigos salían desarmados sin ningún error. La receta que
sí aguanta: escribir la propiedad, **`compile_blueprint`**, guardar, y después
**releer el asset de disco** para comprobarlo.

| Caso probado en PIE | Resultado |
|---|---|
| El enemigo te ve | los 3, `Target` = `BP_ThirdPersonCharacter_C_0` |
| Te encara | 174,5° medidos contra 174,5° deseados |
| Te hace daño | **100 → 0**; el jugador muere |
| Te suelta fuera de rango | sí, por distancia |
| Patrulla | **654 cm** recorridos a **160 cm/s**, con animación de andar |
| Vuelve a engancharte | se planta a **1498 cm**, justo en el borde de los 1500 |
| Le disparas | **60 → 35 → 10 → 0**, 25 por tiro |
| Al morir | suelta **3 pickups** (6 → 9) |

**Tres enemigos de serie te mataban en menos de cuatro segundos** nada más
aparecer, lo que dejaba el sandbox inservible para probar cualquier otra cosa.
De ahí que la vista bajara de 2200 a 1500, la cadencia subiera de 1,1 a 1,8 s y
el daño del láser enemigo bajara de 10 a 8.

### El arma se sobrecalienta a los 10 disparos

`AWeaponBase` cuenta `ShotsFired` y a `ShotsBeforeOverheat` (10) se pone
caliente durante `CooldownTime` (5 s). **El calor sube ANTES de trazar:** el
disparo número diez sale, y es ese el que deja el arma caliente. Si subiera
después, el jugador perdería un disparo sin saber por qué.

| Disparo | Sale | Contador | Caliente |
|---|---|---|---|
| 1-5 | sí | 1-5 | no |
| 6 | **no** | 5 | no — lo frenó la cadencia, no el calor |
| 7-10 | sí | 6-9 | no |
| 11 | sí | **10** | **sí** |
| 12 | **no** | 10 | sí |
| tras 5,5 s | sí | **0** | no |

### El medidor es la silueta del arma

`T_UI_BlasterSilueta` es un render ortográfico del propio `SM_Blaster`, no un
icono dibujado: emisión blanca sobre fondo transparente, 512×259.

**El blaster venía girado en el `.blend`** porque allí está colocado contra la
mano, así que la caja envolvente en mundo salía en diagonal y la primera
silueta era un tubo inclinado ilegible. Hay que poner la rotación a cero y
construir la cámara **por los ejes propios de la pieza**: mira por el eje más
fino, con el cañón horizontal.

`M_UI_WeaponHeat` es de dominio **interfaz** y mezcla traslúcida —sin eso el
alfa no recorta nada y sale un rectángulo—. El parámetro `Calor` hace dos cosas
a la vez: la máscara de relleno de abajo arriba (`If` sobre la V del UV contra
`1 − Calor`) y el color, que interpola verde vivo → rojo. Lo que queda sin
rellenar va en verde apagado.

El HUD lo mueve en `AlCambiarCalor`, suscrito a `OnWeaponHeatChanged` del
`UEquipComponent`. **La UI escucha al componente, no al arma:** el arma nace y
muere con la ranura, y una suscripción suya no sobreviviría al cambio.

**El `Tick` del widget es lo único que no es por eventos, y es a propósito.** El
delegado solo avisa al empezar y al acabar el enfriado; sin el tick la silueta
se quedaría roja los cinco segundos y saltaría a verde de golpe, en vez de
verse bajar. Es presentación pura.

Comprobado mirando la captura, que es como se juzga una pieza de interfaz:
verde en frío, **naranja-rojo con la barra casi llena** a los 10 disparos.

### El hitmarker

Cuatro marcas diagonales alrededor de la mira (`ImpactoNE`, `_NO`, `_SE`,
`_SO`), 0,18 s, blancas al herir y **rojas al matar**. Solo se encienden con lo
que tiene `UHealthComponent`: acertar a una caja no es acertar a nadie. El dato
se lee **después** de aplicar el daño, así que `IsDead` ya recoge el disparo que
mata. Cazado en una captura a media ráfaga, con el láser entrando en la cabeza
del enemigo.


### El medidor del arma se quedaba rojo al morir

Reportado como «se bugueó el widget del arma al calentarse», y el calor es la
mitad de la historia: el medidor se queda **congelado en el último valor** en
cuanto deja de llegar quien lo actualiza.

El medidor lo mueven dos cosas: `OnWeaponHeatChanged`, que avisa al disparar y
al acabar el enfriado, y el `Tick` del HUD, que es quien lo ve **bajar** durante
los cinco segundos de sobrecalentamiento. Si mueres en mitad de ese tramo —que
es justo cuando mueres, porque acabas de vaciar el arma— no pasa ninguna de las
dos: el arma se queda como estaba, el delegado ya no suena y el `Tick` no
encuentra peón. La silueta se queda **roja en la esquina** bajo el «HAS MUERTO»,
y ahí sigue.

`AlMorirJugador` apaga ahora el medidor: `PonerCalor 0` y la silueta a
`Collapsed`. Es el mismo criterio que ya tenía `AlDesenfundar` — **el medidor
solo existe mientras hay un arma en la mano**— aplicado al caso que faltaba.

**Y detrás parecía haber algo peor, pero no lo había.** Midiendo en PIE apareció
el jugador muerto y con el `PlayerController` **sin peón**: `GetPlayerPawn`
devolvía `None` aunque el personaje seguía en el mapa apuntando a ese mismo
controlador. Como `Reaparecer()` empieza con `GetPawn()` y se va sin hacer nada
si es nulo, eso habría significado no volver nunca. Se instrumentó el
controlador para cazarlo y resultó ser otra cosa. Ver abajo.

#### La reaparición funciona: lo que la rompía eran mis recompilaciones

`ASpaceMountPlayerController` lleva ahora `SetPawn` y `PawnPendingDestroy`
sobrescritos con un log, más un volcado de pila cuando el peón se pone a nulo.
El log es el que decide, porque `SetPawn(null)` es justo lo que hace
`PawnPendingDestroy` **sin pasar por `OnUnPossess`**, y por eso mirar solo
`OnUnPossess` no habría visto nada.

Medido en una partida de dos minutos y medio, muriendo a manos de los enemigos
y una vez por `ApplyDamage`:

| Qué | Veces |
|---|---|
| `AlMorir` | **7** |
| `Reaparecer`, siempre con vida 100 | **7** |
| `SetPawn` | 3, y las tres al poseer **al arrancar** |
| `SetPawn(null)` o `PawnPendingDestroy` | **0** |

Y al terminar: `GetPlayerPawn` y `GetControlledPawn` devuelven los dos el
personaje, `MOVE_WALKING`, mochila de 40 casillas. **El controlador no pierde el
peón nunca.**

Entonces, ¿de dónde salía el estado roto? De **recompilar Blueprints con la
partida corriendo**. En la tanda anterior se compilaron `BP_Astronaut`,
`ABP_Astronaut`, los dos de arma, el del enemigo y el HUD en mitad de PIE:
Unreal **reinstancia** los actores al recompilar y la posesión se queda atrás.
Es la misma regla que ya estaba escrita para los widgets —salir de PIE antes de
tocar assets por MCP— y la medición la amplía: **un diagnóstico tomado después
de recompilar en caliente no describe el juego, describe la recompilación.**

La red de seguridad se deja puesta igualmente, porque no cuesta nada: tras
reaparecer, un temporizador de 0,25 s comprueba `GetPawn()` y vuelve a poseer si
falta. Va en temporizador y no al final de `Reaparecer` porque ahí el peón
todavía es válido; si algún día se pierde, se pierde después. Nunca ha llegado a
dispararse.

**Ojo con una pista falsa del mismo rato.** El log tenía *«La función o el
evento "AlAcertar" no coinciden con la firma necesaria»*, que parecía el culpable
del widget roto. No lo era: `OnHitConfirmed` pasó a tres parámetros al añadirse
el multiplicador por zona, y `AlAcertar` **ya estaba actualizado en disco**; el
error salía de la copia vieja que el editor tenía en memoria al recompilar. Un
error de compilación en el log no dice que el asset esté mal, dice que lo estaba
cuando se compiló.

### Lo que esta tanda deja abierto

- ~~El jugador llega a 0 de vida y sigue jugando.~~ **Resuelto**: muere,
  pierde el mando, el HUD pinta «HAS MUERTO» y reaparece a los 3 s. Ver
  «Muerte y reaparición» al final.
- **El astronauta se ve negro en PIE.** La iluminación del sandbox no está
  construida y el personaje sale en silueta. No es del material.
- **No se ha comprobado si los enemigos se disparan entre ellos.** Puestos en
  fila hacia el jugador, el trazo de uno pasa por el de delante.
- **El enemigo no se mueve al combatir:** se planta donde te vio. No busca
  cobertura ni se acerca.
- **Nada de esto se ha jugado con mando ni teclado en una partida larga.** Las
  medidas salen de PIE guiado, con capturas para lo visual.

## El primer pase de la UI en partida

Hasta aquí nada de los paneles, las texturas, las celdas ni los iconos se había
visto en PIE: sólo en la vista previa del widget, que no es una partida. El pase
se hizo con los 23 ítems del catálogo metidos en la mochila, uno por familia
como mínimo, y una captura del visor de la partida.

**Lo que salió bien**, mirando la captura a tamaño real:

- Los 23 iconos se pintan y se distinguen entre sí a 64×44. El anillo del
  Helio-3, las chapas de la chatarra, la pistola y el cortador se reconocen.
- El marco de 9 slices se ve como marco: canto achaflanado y borde acero-cian,
  sin costuras ni esquinas deformadas.
- El color de familia llega al borde de la casilla: recurso azul, consumible
  verde, herramienta ámbar, arma rojo, artefacto morado.
- El contorno de 1 px hace legible el texto sobre el terreno lunar claro.

### El panel se sale de la pantalla y esconde dos objetos

Con 23 ítems dentro, **la mochila mostraba 21**. «Hielo de agua» y «Placa de
circuito» no aparecían en ninguna parte, y las casillas vacías saltaban de la
30 a la 33.

No es un fallo del inventario: es que **la rejilla pinta 8 columnas y sólo 6
caben en pantalla**. El paso entre columnas, medido sobre la captura, es de
**115 px** (celda de 109 más 6 de separación), así que la columna 7 empezaría
en 1529 y la pantalla mide 1525.

| Medida en la captura | Valor |
|---|---|
| Ancho de celda | **109 px** |
| Paso entre columnas | 115 px |
| Columnas visibles de 8 | **6** |
| Ítems escondidos | 2 |

**La celda no mide lo que dice `MinDesiredSlotWidth`.** Ese valor es un mínimo,
no un tamaño: el `UniformGridPanel` da a todas las celdas el ancho de la más
ancha, y el nombre del ítem no se corta ni se parte en líneas, así que
«Racion de campana BRP» estira las cuarenta casillas de 64 a 109. El panel
resultante mide unos 950 px, nace a 823 y se va 250 px más allá del borde.

Que el borde recorte su dibujo no evita esto: **recortar no impide que el hijo
pida tamaño**. Son dos cosas distintas y es la segunda la que manda aquí.

La lección repetida: **una celda de rejilla se mide en partida con la pantalla
real, no en la vista previa del widget**, donde el panel flota sin bordes que
lo limiten.

### La barra rápida pisa el texto

En la barra, con celdas bastante más estrechas que las de la mochila, el nombre
y la cantidad se solapan: «Moscovio-1» y su 14 se montan, y «Fragmento
alienigena» no cabe. Esto está visto en la captura, **no medido**: el intento de
medir el ancho de la barra por píxeles se contaminó con el terreno iluminado
detrás, y no se da un número por bueno sin que la medida lo sea.

## El rediseño de la UI por convención del género

El pase anterior dejó el panel desbordado y la barra con el texto pisado. La
causa de los dos era la misma y estaba en la celda, no en los paneles: **la
casilla llevaba el nombre del ítem dentro**.

**Ningún juego del género hace eso.** Minecraft, Tarkov, Starfield, Diablo y No
Man's Sky ponen en la casilla **icono y cantidad**, y el nombre en otro sitio:
tooltip al pasar el ratón o panel de detalle. El nombre dentro de la celda es lo
que estiraba las cuarenta casillas de 64 a 109 px, porque el texto no se corta
ni se parte en líneas y el `UniformGridPanel` da a todas el ancho de la más
ancha.

Quitado el nombre, la celda vuelve a medir lo que se le pide y los dos fallos
desaparecen a la vez. No hizo falta bajar a 6 columnas ni partir el texto.

### Qué hace ahora cada capa de la celda

| Capa | Antes | Ahora |
|---|---|---|
| `IconoImg` | relleno 7/9/7/11, alfa 0,82 | relleno **5 uniforme**: el icono llena la celda |
| `SlotLabel` | nombre del ítem, fuente 6→8, centrado arriba | **número de tecla**, fuente 10, ámbar, arriba a la izquierda, **solo en la barra** |
| `QtyLabel` | 12, abajo a la derecha | **13**, abajo a la derecha |
| tooltip | no había | **el nombre del ítem**, como en Minecraft o Diablo |

**La casilla vacía ya no muestra su índice.** Numerar las casillas libres no lo
hace ningún juego: una casilla vacía es un hueco, no un dato.

**Celda cuadrada, 64×64 en los tres sitios.** Antes era 64×44 en la mochila y el
cofre y 64×54 en la barra: tres medidas distintas para la misma cosa. La celda
cuadrada es la convención del género y hace que la misma pila se vea igual
dondequiera que esté. La separación sube de 3 a 4 px.

### El número de tecla no salía: `HacerBarra` iba después de `Rellenar`

Puesto el número en el grafo, en partida no aparecía. No era el grafo de la
celda: en `RefrescarBarra`, `HacerBarra` —que es quien pone `EsBarra`— se
llamaba **después** de `Rellenar`, así que cuando la celda decidía qué pintar
todavía creía no ser la barra y colapsaba la etiqueta. Reordenado: `HacerBarra`
primero.

De paso, la ranura vacía de la barra ya no recibe su índice como nombre: ese
texto ahora va al tooltip, y un tooltip «4» sobre un hueco es ruido.

### La mochila va centrada, y el cofre a su izquierda

Con el cofre pegado al eje por su derecha y la mochila por su izquierda, **sin
cofre abierto la mochila quedaba descentrada** y se leía como si faltara medio
menú. Ahora la mochila va centrada en pantalla siempre y el cofre cae a su
izquierda, que es la disposición de Starfield y Tarkov: lo ajeno a un lado, lo
tuyo al otro.

**El cofre va a −312 px del centro, que es un número acoplado al ancho de la
mochila** (8 columnas × 68 + márgenes ≈ 580, media 290). Si cambia el número de
columnas hay que revisarlo. Se aceptó a propósito: la alternativa era meter los
dos paneles en un `HorizontalBox`, que obliga a reparentar widgets y arriesga
las referencias del grafo por una ganancia que en greybox no se nota.

Los paneles pasan además a **ajustarse a su contenido** (`auto_size`): antes
tenían tamaño fijo escrito a mano (la mochila 996 px de ancho, el cofre 500×230)
y el aviso de interacción tenía offsets sin sentido (bottom 1307 sobre una
pantalla de 862). Ahora el aviso va centrado al 62% de alto, bajo la mira.

### El medidor del arma ya estaba en su esquina: lo que fallaba era el tamaño

Abajo a la derecha es donde ponen el estado del arma Halo, Destiny, Borderlands
y Call of Duty, y ahí estaba. Lo que no se leía era el tamaño: **150×76 px**
para una silueta de blaster con una barra de calor dentro. Sube a **208×105**,
un 39% más, y se separa un poco más del borde (−34/−30).

| Texto del HUD | Antes | Ahora |
|---|---|---|
| Nombre del personaje | 15, tracking **264** | 15, tracking **120** |
| Cifra de vida | 12, sin tracking | **14**, tracking 40 |

El tracking de 264 separaba tanto las letras que «Matteo Amstrong» se leía como
letras sueltas; 120 mantiene el aire sin romper la palabra. La cifra de vida es
de las pocas que se miran en combate y estaba más pequeña que la cantidad de una
casilla.

### Comprobado en partida, no en la vista previa

Dos pases de PIE en `L_TestSandbox` con los 23 ítems del catálogo dentro:

| Caso | Primer pase | Tras los arreglos |
|---|---|---|
| Ítems visibles de 23 | **23** (antes 21) | 23 |
| Columnas visibles de 8 | **8** (antes 6) | 8 |
| Mochila centrada | no, pegada al eje | **sí** |
| Números 1-9 en la barra | **no salían** | **sí**, ámbar arriba a la izquierda |
| Texto pisado en la barra | **no** | no |

### Lo que este pase deja abierto

- **El nombre solo está en el tooltip.** No hay panel de detalle con peso,
  descripción ni efecto del ítem, que es lo que tienen Tarkov o Starfield.
- **Sigue sin haber hover ni pulsación**: la celda solo distingue marcada de no
  marcada.
- **El número de tecla roza el icono** en algunas celdas de la barra. Se ve, pero
  un icono más pequeño o un número en su propia esquina quedaría más limpio.
- **El arrastre con ratón no se ha vuelto a probar** con la celda nueva. La
  geometría cambió, así que la prueba anterior no cuenta.

### El fantasma del arrastre salía en blanco

Quitar el nombre de la celda rompió algo que no se ve en el inventario sino
**bajo el ratón**. `NuevaOperacionArrastre` clona la casilla para hacer de
fantasma y la rellenaba pasando **`null` en el pin del ítem**: eso bastaba
cuando la celda pintaba el nombre, pero ahora sin ítem no hay icono, y lo único
que quedaba era la cantidad sobre un borde. Se arrastraba a ciegas.

La celda **no guardaba el ítem**: `Rellenar` lo recibía, lo usaba para cargar el
icono y lo tiraba. Ahora hay una variable `MiItem` que `Rellenar` escribe y el
clon recibe, así que el fantasma es de verdad una copia de lo que se mueve.

Tres cosas del camino que conviene saber:

- **`EdGraphPinType` no deja escribir `pin_category` ni `pin_sub_category_object`
  desde Python.** La salida es coger el tipo de una variable que ya exista
  (`get_member_variable_type`), **exportarlo a texto**, cambiar ahí la clase y
  reimportarlo con `import_text`.
- **`change_member_variable_type` devolvió `false` y aun así cambió el tipo.**
  Releído, `MiItem` es `ItemDataAsset`. Es la regla de siempre del proyecto: el
  booleano no es la comprobación, releer sí.
- **Tras un `Edit` fallido o una sesión reanudada hay que volver a leer el
  grafo**, aunque la revisión no haya cambiado: el toolset pide sesión de
  lectura viva y si no responde `[no-read-session]`.

**El arrastre con ratón de verdad no se pudo probar en esta tanda.** No es que
fallara: la sesión de Windows estaba bloqueada (ninguna ventana en primer
plano), así que el ratón sintético lo frena UIPI y en segundo plano no existe la
acción de arrastrar. Lo que sí quedó comprobado sin ratón: el `UserWidget` de la
casilla sigue siendo `Visible` —la trampa clásica que mata los eventos de
ratón—, `OnDragDetected` devuelve operación sólo con la casilla ocupada, y el
fantasma ya nace con su ítem.


## El pase de tester del bloque 2

Primer pase completo en partida, con ratón de verdad. Dos cosas lo hicieron
posible y conviene saberlas: la sesión de Windows estaba desbloqueada, así que
el ratón sintético ya no lo frena UIPI, y las capturas salen de
`app_screenshot` sobre la ventana del editor, no del comando `shot` —con el
ratón libre `shot` captura el **visor del editor**, no la partida, y
`HighResShot` sale sin interfaz.

### Lo que el pase encontró: el medidor no volvía al reaparecer

El arreglo de esta misma tanda —apagar el medidor del arma al morir— **dejaba
un agujero nuevo**: `AlReaparecer` no lo volvía a encender. Como reaparecer no
cambia lo que llevas en la mano, volvías con el arma fuera y la esquina vacía,
y seguía así hasta enfundar y desenfundar.

Se ve en la captura y no en el código: `IsDrawn` era cierto y la silueta estaba
`Collapsed`. `AlReaparecer` pregunta ahora al `UEquipComponent` y la enciende si
el arma sigue fuera. **Un arreglo de visibilidad necesita el camino de vuelta**,
y eso es justo lo que un pase de tester pilla y una lectura del grafo no.

### Lo verificado, con números

| Caso | Resultado |
|---|---|
| Coger la pistola del suelo con `RecogerDelSuelo` | ranura **0**, `HasEquippable` cierto |
| Desenfundar | `IsDrawn` cierto, el arma en la mano |
| Disparar | el calor sube, medidor **verde** en su esquina |
| Morir con el arma fuera | medidor apagado, «HAS MUERTO» en pantalla |
| Reaparecer | vida **100**, andando, mochila intacta, **medidor de vuelta** |
| Daño al enemigo | 60 → **35** con 25, muere al siguiente |
| Botín al morir | pickups **5 → 8** |
| Mochila | 40 casillas, **8 columnas visibles**, peso en la cabecera |
| Barra rápida | 9 ranuras con icono, cantidad y número de tecla |

### El arrastre con ratón, por fin probado

Era el pendiente más viejo del inventario. Hecho con ratón real sobre la
partida, no llamando al C++:

| Gesto | Resultado |
|---|---|
| Arrastrar a casilla vacía | Moscovio pasa de la **9** a la **11** |
| Clic derecho para partir | 7 → **3 y 4** |
| Arrastrar a TIRAR | sale de la mochila (12 → 11 casillas, 120,2 → **116 kg**) y aparece en el suelo: Cristal de silicio **x7 a escala 0,60** |
| Fantasma bajo el ratón | se ve, con su icono |

**El arrastre sintético necesita pausas.** Los primeros intentos movían el ratón
de golpe y solo quedaba la casilla marcada: Slate no llega a procesar el
recorrido si los eventos entran en el mismo milisegundo. Con esperas de 0,2-0,4 s
entre movimientos sale a la primera. Nada de esto es un fallo del juego, pero
quien repita la prueba perderá media hora si no lo sabe.

### Lo que el pase deja abierto

- **Los 6 pickups del pase eran los que quedaban, no los que hay.** Contados
  en el mundo de juego son **15**, mas tres cofres: ocho montones del
  sandbox, los seis del crafteo y un moscovio suelto. La pistola no sale en
  esa cuenta porque ya estaba recogida. Los 6 de la tanda anterior salieron
  de contar a media partida, con varios montones ya en la mochila. Lo que sí
  es falso es el 21 + 3 que decía este documento.

  **Y el .umap no se puede auditar con `strings`.** El paquete va comprimido,
  así que sólo asoman algunos nombres de actor: salieron 12 de los 15 que hay
  de verdad. Para contar actores, el editor; el fichero no sirve. Está además
  en Git LFS, de modo que `git show <commit>:<mapa>` devuelve el puntero de
  130 bytes y no el nivel: comparar versiones pide `git lfs`.
- **El sobrecalentamiento completo no se pudo medir por script**: `FireInterval`
  es `EditDefaultsOnly` y no se puede bajar en la instancia, así que diez
  disparos seguidos piden diez llamadas separadas. Los números de la tabla del
  calor siguen siendo los de la tanda anterior.
- **Cofres, zoom de apuntar y teclado real sin probar** en este pase.
- **El astronauta se sigue viendo casi negro**: la iluminación del sandbox no
  está construida.
## Muerte y reaparición

El jugador ya no sigue jugando con la vida a cero. `ASpaceMountPlayerController`
escucha el `UHealthComponent` de su peón: al morir corta el input, para el
movimiento, quita la cápsula del canal de visibilidad y emite `OnPlayerDied`;
a los **3 s** teletransporta el **mismo peón** al `PlayerStart`, le devuelve la
vida y emite `OnPlayerRespawned`.

**Se reaprovecha el peón, no se genera otro.** Ese peón lleva el
`UInventoryComponent`, el `UEquipComponent` y la barra rápida, todo verificado;
un peón nuevo empezaría con la mochila vacía. `bLoseInventoryOnDeath` existe
por si algún día se quiere lo contrario, y está en `false`.

**El constructor NO apaga el Tick, y eso es deliberado.** La regla del proyecto
prohíbe `Tick` para inventario, daño y crafteo, y por costumbre lo apagué aquí
también: `APlayerController` usa `PlayerTick` para **leer el teclado y el
ratón**, así que el personaje se quedó clavado y la cámara dejó de girar, sin
un solo aviso. La muerte y la vuelta no lo usan igualmente: una es un evento
del componente y la otra un temporizador.

El HUD pinta `PanelMuerte` («HAS MUERTO» / «Reapareciendo…») suscrito a esos dos
delegados; nace `Collapsed`.

### Las tres muertes salen de una simulación, no de ángulos escritos

`A_Astronaut_DeathKnees` (2,83 s), `_DeathBack` (2,50 s) y `_DeathSlump`
(1,63 s) viven en `Animations/Death/`. `ABP_Astronaut` tiene tres estados de
muerte y un alias global `Vivo`, y elige variante con `DeathVariant`, un entero
al azar 0-2 que se fija **una sola vez**, en el fotograma en que `IsDead` pasa a
cierto.

Cada clip es: un tramo **animado a mano** con el golpe y el instante dramático,
y a partir de ahí **física de cuerpos rígidos** con el suelo puesto. Los
contactos no se buscan, salen solos.

**Por qué no se hacen a mano.** La primera versión escribía la pose final en
grados y luego subía la pelvis hasta que el vértice más bajo tocara el suelo.
Eso garantiza que **un** punto toque, no que el cuerpo se apoye: `DeathBack`
acababa con la cadera a 30,4 cm y **los pies a 38,6**, flotando con las piernas
en alto. Y no se vio porque los renders de revisión **no tenían suelo**: sin una
referencia de apoyo, un cuerpo tumbado y uno suspendido a 30 cm se ven igual.

**Regla: una pose de contacto se revisa con el suelo a la vista.**

Las cajas de colisión tampoco se inventan: cada una es la caja envolvente de los
vértices que el skin pesa a esos huesos, medida en el espacio del hueso. Por eso
el torso incluye la mochila —26 cm por detrás— y el cuerpo boca arriba se apoya
en ella, que es lo que pasaría de verdad.

### Seis fallos de la simulación, y ninguno dio error

| Síntoma | Causa |
|---|---|
| Medio esqueleto a 10 m de altura | Las cajas de los brazos incluyen la hombrera y **nacen dentro del torso**; el solver separa una penetración de un golpe |
| Lo mismo, ya con las cajas estrechas | El tramo animado **no estaba plantado**: los miembros arrancaban metidos en el suelo |
| Los pies enterrados 9,8 cm **de pie y quieto** | La caja orientada al hueso del pie tiene esquinas por debajo de la suela, porque ese hueso baja inclinado 28°. Va alineada al **mundo** |
| Salía disparado 4 fotogramas tras soltar | El relevo cinemático→dinámico. Se arrancó la física **ya en la pose de suelta**, parado |
| La cabeza 26 cm **bajo tierra** | Torso 70 kg contra cabeza 4: la articulación gana al contacto. Masas acotadas a [3, 26] kg |
| **Los pies más altos que la cadera** boca arriba | El límite de la cadera estaba **al revés**: puse flexión 45° y extensión 90°. Una cadera flexiona ~120° y extiende ~20°, y tumbado la pierna necesita +90 para quedar plana |

El mismo error del revés apareció en el **hombro** (±85° dejaba el brazo de
arriba clavado vertical al caer de costado). Acabó sin límites: una rótula
muerta no tiene tope útil en una caída, y el codo sí lo conserva.

**La tercera muerte cambió de intención.** Era «se agarra el pecho y cae de
costado» y se descartó tras cinco intentos: el brazo de arriba quedaba
suspendido **por encima del hombro oscilando** entre 60 y 68 cm con el torso ya
quieto a 26, y no se encontró qué lo sostenía. Ahora es una caída **de bruces**,
que usa la misma dinámica que las otras dos.

**Hay una red de seguridad y conviene saberlo.** Al escribir cada fotograma se
mide el vértice más bajo y, si queda bajo cero, se sube el cuerpo **entero** lo
justo para apoyarlo. No deforma la pose y nunca baja, así que durante la caída
no toca nada. Lo mayor que llegó a corregir fueron 22 cm en la de rodillas.

### Comprobado en PIE, no solo en Blender

| Caso | Resultado |
|---|---|
| Transferencia Blender → Unreal | **menos de 1 cm** de diferencia hueso a hueso |
| Rodillas: pelvis / cabeza / pie | 55,3 / 24,9 / 72,6 cm (Blender: 55,4 / 24,9 / 73,3) |
| Espaldas: pelvis / cabeza | 23,2 / 52,8 (Blender: 23,4 / 53,0) |
| Bruces: pelvis / cabeza | 31,5 / 38,5 (Blender: 31,5 / 38,5) |
| Vértice más bajo, las tres | **0,00 cm**: apoyadas, ni hundidas ni flotando |
| Salen las tres variantes | sí, 0, 1 y 2 en tres enemigos |
| El jugador muere y vuelve | 100 → muere → `MOVE_NONE` → a los 3 s **100 de vida** y `MOVE_WALKING` |
| La mochila sobrevive | **40 casillas** antes y después |

`CorpseLifeSpan` del enemigo pasó de 0 a **3,5 s**: con 0 el cuerpo se esfumaba
en el fotograma del disparo y no se veía ninguna animación. Da de sobra para la
más larga, que son 2,83 s.

### Lo que las muertes dejan abierto

- **La gravedad de la simulación es la de la Tierra**, 9,81. El mismo clip se
  reproduce en Luna, Marte y Fobos, así que no hay una «correcta» que hornear;
  a 1,62 la caída duraría 2,5 veces más y el cuerpo se esfumaría antes de
  posarse. Cuando haya clips por planeta, se resimula cambiando una línea.
- **No hay colisión entre piezas del propio cuerpo.** Se apagó por estabilidad,
  así que un brazo puede atravesar el pecho. Los límites angulares evitan lo
  peor.
- **No hay ragdoll en ejecución**: son clips horneados. Un enemigo que muera en
  una pendiente o encima de una caja atravesará el suelo igual.
- **El astronauta se sigue viendo casi negro en PIE.** La iluminación del
  sandbox no está construida; no es del material ni de la animación.

**El `.blend` guarda el ragdoll montado.** Hay unos ochenta objetos `RB-`,
`JNT-` y `SUELO-rb` con sus cuerpos rígidos y constraints, para poder
resimular sin rehacerlos. Están ocultos al render y los scripts de export y de
revisión los esconden a mano; si se añade otro render al archivo, hay que
acordarse de ellos.

## «Disparar no funciona»: no era el clic, era la ranura

El informe era que el clic izquierdo y el derecho no hacían nada. Lo primero
fue descartar el camino del input, y estaba entero y correcto:

| Eslabón | Estado |
|---|---|
| `IA_Fire` → `LeftMouseButton`, `IA_Aim` → `RightMouseButton` | en `default_key_mappings` |
| `IMC_Default` añadido en `BP_ThirdPersonPlayerController` | prioridad 0, en `BeginPlay` |
| Eventos `IA_Fire` / `IA_Aim` en el personaje | cableados |
| `TryDraw` → `IsDrawn` → `FireEquipped` con la pistola en la ranura elegida | los tres `true` |

El fallo estaba un paso antes, y se reprodujo en PIE recogiendo objetos en un
orden concreto:

| Recoges | Cae en | Ranura empuñada | Clic derecho |
|---|---|---|---|
| Kit de parches | 0 | 0 | — |
| Pistola láser | **1** | **sigue la 0** | **no pasa nada** |

Con un consumible en la mano, el clic derecho llama a `TryDraw` sobre un
botiquín y devuelve `false` sin decir nada. El jugador no tiene forma de saber
en qué ranura cayó el arma: tiene que abrir la mochila y buscarla.

**Tu primera arma se queda empuñada sola.** `AddItem` recuerda la primera
casilla nueva que abre y, si lo añadido es `EItemType::Weapon` y cae en la
barra, mueve la selección allí.

La regla es **«no llevas arma»**, no «no llevas nada». Con la versión estricta
—solo si la ranura está vacía— este mismo caso seguía roto, porque la ranura 0
tenía el kit. Si ya llevabas un arma no se toca: cambiarte el arma de la mano
al pasar por encima de otra sería peor que el problema que resuelve.

Verificado por el camino real, llamando a `RecogerDelSuelo` —la función de la
tecla F— sobre los pickups del mapa, no con `AddItem` desde Python:

| Caso | Resultado |
|---|---|
| Kit y luego pistola | ranura **1**, pistola en la mano |
| `HasEquippable` / `TryDraw` / `IsDrawn` | los tres **true** |
| `FireEquipped` | **true** |

### La puntería enemiga: dispersión en el arma, no en la IA

Tres enemigos acertaban **siempre**, porque `AWeaponBase::Fire` traza de sus
ojos a los tuyos sin nada que lo desvíe. `SpreadDegrees` es el semiángulo del
cono y vive en el arma, no en el controlador: un arma enemiga mejor es
simplemente un arma con menos cono, y la del jugador se queda en **0**, porque
su mira está en el centro de la pantalla y un láser que no va exactamente ahí
se siente roto.

El cono se abre sobre la dirección ya resuelta, con `FMath::VRandCone`, así que
nace en el **cañón** y no en la cámara.

`BP_Weapon_EnemyLaser` va a **6°**. Medido disparando de verdad y contando la
vida que baja:

| Distancia | Tiros | Aciertos | Acierto |
|---|---|---|---|
| 400 cm | 24 | 7 | **29%** |
| 900 cm | 24 | 10 | **42%** |

Son 24 tiros por tanda, así que la diferencia entre las dos filas está dentro
del ruido; lo que no lo está es la caída desde el 100% de antes.

El radio de visión baja además de 1500 a **1100 cm** y el de pérdida de 1900 a
**1400**, en `BP_EnemyAI_Dummy`.

### El medidor de calor solo sale con el arma en la mano

`SiluetaArma` nace **`Collapsed`** y el HUD se suscribe a `OnEquippedChanged`
del `UEquipComponent`: al desenfundar pasa a `HitTestInvisible` y al enfundar
vuelve a `Collapsed`. Antes estaba siempre en pantalla, también con las manos
vacías, anunciando el calor de un arma que no llevabas.

Va al delegado del **componente** y no del arma, por lo mismo que el calor: el
arma nace y muere con la ranura, y una suscripción suya no sobreviviría al
cambio.

### Los dos paneles se centran como par

El panel del cofre se salía por la izquierda de la pantalla y no se veía su
primera columna. La causa era un número acoplado: la mochila iba clavada en el
centro y el cofre a **−312 px**, una cifra sacada del ancho que la mochila
tenía entonces. Con un cofre de 8 columnas —la caja de repuestos, 24
casillas— el par no cabe de esa manera.

`ColocarPaneles` mide los dos en ejecución y reparte el ancho total a los lados
del centro, así que entra cualquier cofre sin números acoplados a nada. Sin
cofre abierto, la mochila vuelve al centro.

**`ForceLayoutPrepass` no es opcional.** `GetDesiredSize` justo después de
rehacer las celdas devuelve el tamaño del refresco *anterior*, así que el panel
se colocaría siempre un cambio por detrás.

Se llama al final de `RefrescarCofre`, **fuera** del `if` que comprueba el
cofre, para que corra también cuando no hay ninguno abierto.

Dos detalles del DSL que costaron una ronda cada uno:

- **`(break Vector2D ...)` no vale**: el tipo tiene break nativo. Es
  `KismetMathLibrary.BreakVector2D`.
- **Tras un `Edit` fallido hay que volver a leer el grafo** aunque la revisión
  no haya cambiado: el error invalida la sesión de lectura y el siguiente
  intento se rechaza por «stale revision».

### Lo que esta tanda deja abierto

- **El clic real sigue sin probarse desde aquí.** El `LocalPlayer` no se alcanza
  desde Python, así que no se puede inyectar input de Enhanced Input: todo lo
  anterior se ejerce por el camino de C++ y de las funciones del Blueprint. El
  mapeo de teclas sí está leído del asset.
- **La dispersión es la misma a cualquier distancia.** Un cono fijo acierta
  menos de lejos, que es lo que se busca, pero no distingue a un enemigo
  pegado a ti. Si hace falta, el cono puede escalar con la distancia.
- **El cofre y la mochila siguen sin `HorizontalBox`.** Se centran por cálculo;
  reparentarlos sigue descartado por el riesgo a las referencias del grafo.

## Pulido del bloque 2: cámara, zonas de daño y guardia a dos manos

### El zoom ya no salta: `UAimCameraComponent`

Apuntar cambiaba diez propiedades de golpe desde el Blueprint —brazo de cámara,
FOV, `SocketOffset`, los tres interruptores de rotación— y el salto se veía.
Ahora eso vive en un componente C++, `CamaraApuntado`, en
`BP_ThirdPersonCharacter` y en `BP_Astronaut`.

**El Tick está apagado y solo se enciende durante la mezcla.** `SetAiming`
arranca el tick, `FInterpTo` lleva el brazo y el FOV a su destino y, en cuanto
quedan a menos de 0,5 / 0,5 / 0,1 del objetivo, se clava el valor exacto y el
componente **se apaga solo**. Sin ese corte el tick no pararía nunca, porque
`FInterpTo` es asintótico y nunca llega del todo. La regla del proyecto prohíbe
Tick para inventario, daño y crafteo; esto es presentación y dura 0,35 s.

Los valores de reposo (400 / 90 / cero) **se leen del Blueprint en
`BeginPlay`**, no están escritos en C++: si mañana la cámara de cadera cambia,
el componente la sigue.

| Medido en PIE | Valores |
|---|---|
| Brazo de cámara | 400 → 306,8 → 270,2 → 249,1 → 234,0 → 228,1 → 223,9 → 222,3 → **220,0** |
| FOV | 90 → 77,1 → 72,0 → 69,0 → 66,9 → 66,1 → 65,5 → 65,3 → **65,0** |
| El tick después | **apagado** |

### El cuerpo se queda de espaldas: lo manda el arma, no el botón

El personaje se daba la vuelta hacia la cámara al andar hacia atrás disparando.
El bloqueo de yaw existía, pero estaba atado al **botón derecho**: en cuanto lo
soltabas, `bOrientRotationToMovement` volvía a `true` y el cuerpo se giraba
hacia donde andaba.

Y soltar el botón **no enfunda**: `TryHolster()` no lo llama nadie en todo el
código —comprobado—, el arma se queda en la mano hasta que cambias de ranura.
Así que el bloqueo tiene que seguir al **arma desenfundada**, que es lo que
dura. `SetWeaponReady(bDesenfundada)` se llama desde `AlCambiarArma`, o sea
desde `OnEquippedChanged`.

**Y el giro se persigue, no se copia.** `bUseControllerRotationYaw` clava el
cuerpo al control en un solo fotograma, que es un tirón. Se usa
`bUseControllerDesiredRotation` con `RotationRate` a **720°/s**, así que el
giro se ve.

Por eso `SetAiming` (la cámara) y `SetWeaponReady` (la rotación del cuerpo) son
dos funciones y no una: duran cosas distintas.

| Medido en PIE | Sin arma | Con el arma fuera |
|---|---|---|
| `bOrientRotationToMovement` | cierto | **falso** |
| `bUseControllerDesiredRotation` | falso | **cierto** |
| `RotationRate.Yaw` | 500 | **720** |

### Los enemigos disparan mientras andan

`AEnemyAIController::Enganchar` llamaba a `StopMovement()` nada más verte, a
propósito y comentado: «un enemigo que te dispara mientras sigue su paseo no se
lee como que te ha visto». El efecto era que **nunca** disparaba en movimiento.

Ahora el paseo al azar se cambia por avanzar hacia ti:
`ReposicionarEnCombate()` lleva al enemigo hasta `CombatDistance` (700 cm) y
allí se planta. Se llama desde `Enganchar` y desde `Disparar`, o sea desde el
temporizador que ya existía: ni un Tick ni un segundo reloj.

Como avanza **hacia** el blanco y encara al blanco, mirar y andar coinciden, así
que el ciclo de caminar de frente sigue valiendo. No hay animaciones de andar
de lado. `bAdvancesInCombat` en `BP_EnemyAI_Dummy` lo apaga si se quiere el
comportamiento viejo.

### El láser se ve: rayo, fogonazo e impacto

Hasta aquí el disparo era una línea de depuración. `AWeaponBase` monta ahora un
cilindro del motor (`/Engine/BasicShapes/Cylinder`) como rayo, más dos luces
puntuales: una en el cañón y otra en el punto de impacto.

- El cilindro va con **posición, rotación y escala absolutas**: si heredara la
  transformada de la mano, el rayo se movería con el arma en vez de quedarse
  tendido entre el cañón y el blanco.
- Se orienta con `FQuat::FindBetweenNormals(Up, Direccion)` y se escala
  `(r/50, r/50, largo/100)`, porque el cilindro del motor mide 100 cm de alto y
  50 de radio, con el origen en el centro.
- La luz de impacto **solo se enciende si hubo impacto**; la del cañón siempre.
- Se apaga con un temporizador de `BeamLifetime` (0,06 s).

El color va en el arma, así que cada una tiene el suyo: el blaster del jugador
**naranja** (1,0 / 0,28 / 0,06) y el enemigo **cian** (0,15 / 0,95 / 0,85).

| Comprobado en PIE | Resultado |
|---|---|
| El rayo antes de disparar | oculto |
| Al disparar | **visible**, escala (0,03, 0,03, 80,0) — 8 m de largo, 1,6 cm de radio |
| Medio segundo después | oculto otra vez |

### Daño por zona: la cabeza quita 62,5 y el antebrazo 15

`UHealthComponent` tiene `ZoneMultipliers`, un `TMap<FName, float>` con
veinte huesos, y `CriticalThreshold` (1,5) para decidir qué cuenta como
crítico.

| Zona | Multiplicador | Con 25 de base |
|---|---|---|
| Cabeza | **2,5** | 62,5 |
| Cuello | 1,8 | 45,0 |
| Torso y pelvis | 1,0 | 25,0 |
| Muslo y pantorrilla | 0,75 | 18,8 |
| Brazo y antebrazo | 0,6 | 15,0 |
| Mano y pie | 0,5 | 12,5 |

Un hueso que no esté en la tabla **sube por el esqueleto** hasta encontrar uno
que sí (`FReferenceSkeleton::GetParentIndex`, con tope de 64 vueltas por si
hubiera ciclo), así que un dedo cobra lo del brazo sin tener que listarlo.

El daño se multiplica **antes** de aplicarlo, así que sigue habiendo un solo
camino: `ApplyPointDamage` con el valor final. Nadie toca la vida a mano.

#### Tres callejones sin salida antes de dar con la buena

Esto costó cuatro intentos, y los tres primeros fallaron **sin dar error**:

**1. Fiarse de `Hit.BoneName` no vale: la cápsula se come el rayo.** El perfil
de colisión ponía a bloquear el canal de visibilidad en la raíz **y** en la
malla, y la cápsula envuelve el cuerpo entero, así que el trazo chocaba siempre
con ella y volvía con el hueso vacío. Medido: ocho puntos del cuerpo, ocho
`None`, y el multiplicador en x1 pasara lo que pasara.

Se arregla apartando la cápsula del canal (`ECR_Ignore`) y dejando que la malla
sea la que bloquea. Lo que importaba —que al jugador se le pueda disparar, que
es lo que el perfil `Pawn` impedía— lo cumple igual la malla.

**2. Con la malla ya recibiendo el disparo, el hueso sigue siendo mentira.** El
`SK_Astronaut_PhysicsAsset` que generó el import **tiene dos cápsulas enormes**,
no un cuerpo por hueso: devolvía `spine_03` para la cabeza, el pecho, el brazo y
la mano, y `pelvis` para todo lo de abajo.

Ojo con la clave al comprobarlo desde Python: `Hit.BoneName` de C++ sale en el
diccionario como **`hit_bone_name`**; `bone_name` es `MyBoneName`, el del
componente que traza, y en un trazo suelto está vacío.

**3. El punto de impacto tampoco sirve, y la colisión por polígono es peor.**
Como el impacto cae sobre esas cápsulas gordas y no sobre el cuerpo, buscar el
hueso más cercano al impacto daba `clavicle_l` apuntando a la cabeza. Puse
`bEnablePerPolyCollision` en las tres mallas y el resultado fue que **dejó de
acertar del todo**: ni un trazo daba. Revertido.

**Lo que sí funciona: la línea del disparo.** `GetZoneMultiplierForShot(Desde,
Hasta)` mide la distancia de cada uno de los 27 huesos al **segmento** entre el
cañón y el final de la puntería, y gana el más cercano. No depende de la
geometría de colisión, que aquí es mala, y cuando el physics asset tenga un
cuerpo por hueso seguirá valiendo igual.

**La línea llega al final de la puntería, no al punto de impacto.** Lo probé
recortándola en el impacto y un tiro a la cabeza elegía el hombro: el impacto
está sobre la cápsula, bastante por delante del cuerpo, así que el segmento se
acababa antes de llegar al hueso al que apuntabas.

Medido con disparos de verdad, con el enemigo quieto:

| Apuntado a | Desvío | Quitó | Multiplicador |
|---|---|---|---|
| `head` | 0,8 cm | **62,5** | 2,5 |
| `neck_01` | 0,8 cm | 62,5 | 2,5 |
| `spine_02` | 0,1 cm | **25,0** | 1,0 |
| `pelvis` | 0,0 cm | 25,0 | 1,0 |
| `thigh_l` | 0,0 cm | **18,8** | 0,75 |
| `calf_l` | 0,4 cm | 18,8 | 0,75 |
| `lowerarm_r` | 0,2 cm | **15,0** | 0,6 |

**Hay que dejar al enemigo quieto para medir esto.** Con la IA viva se mueve y
gira entre que lo colocas y disparas, y las tres primeras medidas dieron 62,5
las tres por eso, no porque la zona estuviera mal. Se le quita el Tick al
controlador y se le desactiva el movimiento.

#### El hitmarker dice la zona

`AWeaponBase::OnTargetHit` y `UEquipComponent::OnHitConfirmed` llevan ahora un
tercer parámetro, el multiplicador, y `AlAcertar` pinta las cuatro marcas en
**ámbar** cuando pasa de 1,5, rojo al matar y blanco en un impacto normal.

### La guardia es a dos manos

La izquierda ya no cuelga mientras la derecha sostiene el arma. Se resolvió en
Blender con el mismo descenso por coordenadas que el desenfunde, pero con el
objetivo expresado **en el espacio local de `hand_r`** y recalculado en cada
fotograma, así que las dos manos no pueden separarse pase lo que pase.

| Medida | Resultado |
|---|---|
| Error de la muñeca izquierda en `A_Aim` | máx. **0,33 mm**, medio 0,27 mm |
| Separación entre muñecas (f. 1, 7, 13, 19, 24) | 14,13 / 14,12 / 14,11 / 14,12 / **14,12 cm** |
| Extensión del brazo izquierdo | 79,3 % |

**La palma mira al arma, no los dedos.** El primer intento apuntó el eje Y del
hueso —los dedos— hacia el arma y la mano salía plana, con la palma al cielo.
El agarre de apoyo es al revés: la palma contra el arma y los dedos a lo largo
del cañón.

`A_Draw` y `A_Holster` llevan la izquierda con una rampa, así que entra y sale
sola; por eso su error de resolución es mayor (36 mm en los fotogramas duros) y
es correcto: esos fotogramas se mezclan a propósito hacia la pose de reposo.

El `LayeredBoneBlend` del `ABP_Astronaut` tiene ahora **dos filtros de rama**,
`clavicle_r` y `clavicle_l`.

### El *ensure* que tumbaba el editor, resuelto

Este proyecto arrastraba sin explicación un *ensure*
`InvocationList[CurFunctionIndex] != InDelegate` que cerraba el editor. Saltó en
mitad de una prueba de PIE y el volcado lo dijo entero: `AEnemyBase::BeginPlay`
atando `OnDeath` **a un delegado que ya estaba atado**.

Un `BeginPlay` puede correr dos veces sobre el mismo actor, y `AddDynamic` sobre
un delegado dinámico ya atado no es un aviso: para el editor en seco. Los cuatro
`AddDynamic` de `BeginPlay` del módulo van ahora con `IsAlreadyBound` delante:
`AEnemyBase`, `AEnemyAIController`, `ASpaceMountPlayerController` y
`UHealthComponent`.

### Lo que este pulido deja abierto

- ~~El cuello cuenta como crítico.~~ **Resuelto** con el esqueleto en
  centímetros y el physics asset de 16 cuerpos: ahora da 1,8.
- ~~`SK_Astronaut_PhysicsAsset` sigue siendo dos cápsulas.~~ **Resuelto**: son
  16 cuerpos y 15 restricciones. Ver «Hecho: el personaje ya está en
  centímetros».
- **Nada de esto se ha jugado con teclado y ratón de verdad.** El `LocalPlayer`
  no se alcanza desde Python, así que no se puede inyectar input de Enhanced
  Input: el zoom, el bloqueo del cuerpo y el disparo se ejercen por el camino de
  C++ y de las funciones del Blueprint.
- **El rayo es un cilindro con material por defecto**, no un haz con Niagara, y
  no hay sonido: no hay assets de audio en el proyecto.

## Bloque 3 — Crafteo (verificado en PIE)

### `ItemID` necesitaba un catálogo, y no lo había

La regla 4 del proyecto dice que las recetas referencian `FName ItemID`, nunca
rutas de asset. Pero `AddItem` recibe un `UItemDataAsset*`, así que hacía falta
alguien que tradujera de lo uno a lo otro y **no existía**: hasta ahora cada
sitio que necesitaba un ítem ya tenía el puntero a mano.

`UItemRegistry` es un `UGameInstanceSubsystem` que construye el mapa
`ItemID → UItemDataAsset*` la primera vez que se le pregunta y lo guarda entre
niveles. Pregunta al **registro de assets**, no al `UAssetManager`, y eso fue una
decisión, no una casualidad: el AssetManager necesita una entrada
`PrimaryAssetTypesToScan` en `DefaultGame.ini` que este proyecto **no tiene**, y
sin ella devuelve una lista vacía **sin dar ningún error**. Un catálogo que se
queda mudo y vacío es justo el fallo que no se ve hasta que una receta no
produce nada. `UItemDataAsset::GetPrimaryAssetId` ya devuelve
`FPrimaryAssetId("Item", ItemID)`, así que el día que se configure el ini la vía
del AssetManager sigue abierta.

La carga es **síncrona**: son 23 data assets y sus mallas e iconos son soft
refs, así que no arrastra el arte.

### La tabla y la estructura

`FCraftingRecipe : FTableRowBase` con `DisplayName`, `Description`, `Inputs`
(array de `FCraftingIngredient`), `OutputItemID`, `OutputQuantity`,
`RequiredStation` y `bUnlockedByDefault`.

**El id de la receta es el nombre de la fila, y a propósito no se repite dentro
de la estructura.** Guardarlo en los dos sitios es garantizar que algún día no
coincidan.

`DT_CraftingRecipes` lleva siete recetas, no las dos del plan: con dos no se
prueba ni el filtro de estación ni el desbloqueo.

| Receta | Entra | Sale | Estación | Conocida |
|---|---|---|---|---|
| KitParches | Chatarra x2 | Kit de parches | — | sí |
| CeldaEnergia | Helio-3 x1, Chatarra x1 | Célula de energía | — | sí |
| CartuchoOxigeno | Hielo de agua x2, Chatarra x1 | Cartucho de oxígeno | — | sí |
| PlacaDeCircuito | Cristal de silicio x2, Chatarra x1 | Placa de circuito | Banco | sí |
| AleacionTitanio | Regolito x3, Helio-3 x1 | Aleación de titanio | Banco | sí |
| BotiquinBRP | Kit de parches x2, Estimulante x1 | Botiquín BRP | Banco | sí |
| BalizaRescate | Placa x1, Célula x1, Aleación x2 | Baliza de rescate | Banco | **no** |

Las tres últimas encadenan: lo que fabricas es materia prima de lo siguiente.

### Un solo sitio decide si se puede fabricar

`UCraftingComponent` tiene una función privada, `Impedimento()`, y **`CanCraft`,
`Craft` y la UI la llaman todos**. Con la comprobación duplicada, el botón y el
crafteo real acaban discrepando: el botón se ve activo y al pulsarlo no pasa
nada, que es el peor de los dos fallos posibles.

El orden de las comprobaciones importa: primero la estación (es lo accionable:
«ve al banco»), luego los materiales, luego que el resultado exista en el
catálogo, y **al final que quepa en la mochila**. Esa última va antes de quitar
nada, igual que los cofres preguntan antes de mover: una receta que falla no
puede comerse los materiales.

`GetRecipeViews` devuelve `FCraftingRecipeView`, que lleva ya resuelto el ítem
de salida, cuánto tienes de cada ingrediente y el texto del impedimento. **La UI
no toca la tabla ni el catálogo**, igual que la rejilla del inventario solo
recorre `GetSlots()`.

En una estación se listan **también las recetas de mano**: estar en el banco no
puede quitarte lo que ya podías hacer de pie.

### El banco de trabajo

`ACraftingStationBase` es el espejo de `AStorageContainerBase`: malla estática,
esfera de 320 cm, se registra solo en el `UInteractorComponent` por overlap, y
**no abre la UI** — emite `BP_OnOpened` y el Blueprint decide. `StationID` es
`EditAnywhere` por el mismo motivo que `NumSlots` en los cofres: dos bancos
distintos en el mismo mapa sin crear dos Blueprints.

### La E no abría el banco, y la causa era de diseño

Montado todo, el panel se abría llamando al C++ y **no pulsando E**. El
manejador de la tecla llamaba a `TryInteract` solo si el objetivo llevaba un
`UInventoryComponent`; el banco no lleva ninguno, así que delante del banco la E
abría la mochila.

La salida fácil era castear a `ACraftingStationBase` en el personaje. Se
descartó: la regla 2 del proyecto existe para que un dron o una terminal nuevos
funcionen sin tocar al personaje, y un cast por cada tipo nuevo la rompe.

`IInteractableInterface` tiene ahora **`OpensPanel()`**, `BlueprintNativeEvent`
con implementación por defecto `false`. El cofre y el banco la sobrescriben a
`true`; el pickup se queda en `false`. El personaje ya no pregunta «¿qué eres?»
sino «¿tú te abres?».

| CDO | `OpensPanel` |
|---|---|
| `BP_CraftingStation` | **true** |
| `BP_StorageContainer` | **true** |
| `BP_Pickup_Base` | **false** |

**En el DSL, una llamada de interfaz es `(message ...)`, no `(\`Interfaz.Fn\` ...)`.**
La segunda forma crea el nodo de *implementación*, cuyo pin `self` es del tipo
de la interfaz y no acepta un `Actor`; el error lo dice sin rodeos
(«types are incompatible»). Lo correcto es
``(bind _x (message `InteractableInterface.OpensPanel` _actor))``.

### El panel

`WBP_Crafting` es una lista; `WBP_CraftingRecipe` es la fila, con icono del
resultado, nombre, cantidad, los ingredientes con «tienes/necesitas» y el botón.
Cuando falta algo, la fila se tiñe de rojo apagado, el botón se deshabilita y
sale el texto del impedimento en ámbar.

Se suscribe a **`OnInventoryUpdated`, no a `OnItemCrafted`**: fabricar gasta y
mete cosas en la mochila, así que con una sola suscripción la lista también se
repinta al recoger un material del suelo.

La E abre y cierra, como el cofre, y al salir del radio el panel se cierra solo
(`OnComponentEndOverlap`), pero **solo si lo abierto es esa estación**.

### Comprobado en PIE

Los materiales se recogieron con `RecogerDelSuelo`, la función de la tecla F,
sobre los seis montones nuevos del mapa; nada se dio por código.

| Caso | Resultado |
|---|---|
| Kit de parches a mano | Chatarra **26 → 24**, kits **5 → 6** |
| Placa de circuito sin banco | `false`, y **no se gasta nada** |
| La misma, en el banco | Cristal **6 → 4**, placas **0 → 1** |
| Aleación x2 de una vez | Regolito **9 → 3**, Helio-3 **14 → 12**, aleaciones **0 → 2** |
| Receta bloqueada | No sale en la lista y `Craft` devuelve `false` |
| Tras `UnlockRecipe` | Sale, bloqueada por «Faltan materiales: CeldaEnergia x1» |
| E delante del banco | `OpensPanel` cierto → panel con **6 recetas**, estación `Banco` |
| E otra vez | Se cierra, y el ratón vuelve al juego |
| Fabricar con el panel abierto | La fila pasa de «Regolito 9/3» a **«0/3»**, botón gris y aviso |

### Lo que el crafteo deja abierto

- **El clic real en FABRICAR no se ha probado.** El grafo del botón está
  verificado (llama a `Craft` con el `MiRecetaID` y el `MiEstacion` de su fila,
  los dos releídos en partida) y `Craft` está probado, pero nadie ha pulsado el
  botón con el ratón. El control en segundo plano no alcanza la ventana del
  editor y forzarlo exige tomar la pantalla del usuario.
- **No hay estaciones distintas.** Solo existe `Banco`; `RequiredStation` admite
  cualquier nombre, pero no hay ni forja ni laboratorio.
- **Fabricar no cuesta tiempo ni hace ruido.** Es instantáneo, sin barra de
  progreso, sin animación y sin sonido. `OnItemCrafted` está libre para eso.
- **No hay cantidad en la UI.** El botón fabrica de una en una; `Craft` acepta
  `Times` y `GetMaxCraftable` ya dice cuántas caben, pero el panel no los usa.
- **El desbloqueo no se guarda.** `UnlockRecipe` vive en memoria: al reiniciar,
  las recetas vuelven a su `bUnlockedByDefault`.
- **`UItemRegistry` carga los 23 ítems de golpe** la primera vez. Con un
  catálogo de cientos habrá que pasar a carga diferida.

## El enemigo andaba de lado: un rotador con los componentes cruzados

Reportado como «al caminar, de la cadera para arriba no mira al frente». No era
la animación ni el AnimBP: era **un número**, y de los que no dan error.

`RotationRate` de `BP_Enemy_Dummy` valía `(pitch 420, yaw 0, roll 0)`. Con
`bOrientRotationToMovement` —que es el modo en que patrulla— la rotación hacia
la dirección de marcha está limitada por `RotationRate.Yaw`, y con **cero el
cuerpo no gira jamás**: el enemigo se desplazaba conservando el yaw que tuviera,
así que andaba de costado o de espaldas con el ciclo de andar de frente puesto.

La causa es el orden de los componentes: **`unreal.Rotator(roll, pitch, yaw)`**,
no `(pitch, yaw, roll)`. Un `Rotator(0, 420, 0)` escrito pensando en «yaw 420»
guarda **pitch 420**. Caí en la misma trampa al intentar arreglarlo en caliente
y la medición no se movió, que es lo que la delató.

Medido en PIE, con el jugador lejos para que patrullen de verdad:

| Desvío entre el cuerpo y la dirección en la que anda | Antes | Ahora |
|---|---|---|
| Medio, patrullando (37 muestras) | **82,3°** | **7,4°** |
| Peor caso | 110° sostenido | 123,9° (el instante del giro) |
| Respecto al blanco, en combate | — | **0,0°** |

El pico de 123,9° es el fotograma en que elige punto nuevo y empieza a girar: a
420°/s el giro se ve, que es lo que se quiere, en vez de un salto instantáneo.

**El jugador no tenía el fallo**: `BP_ThirdPersonCharacter` estaba en yaw 500 y
`BP_Astronaut` en 360. Era solo del enemigo.

## El desenfunde daba un tirón: había un fotograma sin nada

Reportado como «se buguea la animación de tener el arma en la mano al apuntar».
Medido en PIE siguiendo la altura de la muñeca fotograma a fotograma, el
personaje subía la mano a 33,6 cm y **caía 41,1** hasta la pose de locomoción.

La causa estaba en el reparto: el montaje de desenfundar sonaba en el slot
`UpperBody` y la pose de guardia se lanzaba **en `OnMontageEnded`**, o sea
después de que el montaje terminara de mezclar hacia fuera. Entre lo uno y lo
otro hay un hueco en el que el brazo vuelve a la locomoción, y eso es el tirón.
En la traza se ve literalmente un fotograma con `montaje: null`.

**La guardia ha dejado de ser un montaje.** Ahora es una capa del propio
AnimGraph: un `SequencePlayer` con `A_Astronaut_Aim` entra por un
`LayeredBoneBlend` filtrado en `clavicle_r` y `clavicle_l`, y un `TwoWayBlend`
con **alfa booleano** (`bWeaponReady`, 0,25 s de entrada y 0,3 de salida)
decide si se aplica. El slot `UpperBody` se monta **encima** de esa mezcla, así
que el montaje de desenfundar sale mezclando hacia la guardia y no hacia la
locomoción.

| Medido en PIE | Antes | Ahora |
|---|---|---|
| Pico de la muñeca al desenfundar | 33,6 cm | 32,4 cm |
| **Caída tras el pico** | **41,1 cm** | **2,8 cm** (la respiración de la pose) |
| Mano un segundo después | −6,8 cm | **29,6 cm**, sostenida |

**Un montaje para la guardia no podía funcionar, y la razón no es evidente.**
Lo intenté primero con un slot propio, `Guardia`, por debajo del de
`UpperBody`. El slot funciona —probado suelto, la mano sube a 30 cm y se
queda—, pero `PlayAnimMontage` **para todos los montajes de su mismo grupo**, y
los dos slots viven en el grupo por defecto: el desenfunde mataba la guardia al
empezar. Por eso la guardia tiene que estar fuera del sistema de montajes.

### La cámara tiene tres encuadres, no dos

El otro reproche era que con el arma en la mano la cámara no hacía nada. Era
cierto: el zoom estaba atado a **mantener** el botón derecho, y al soltarlo la
cámara volvía del todo a la cadera aunque el blaster siguiera empuñado.

`UAimCameraComponent` tiene ahora un estado intermedio, y un solo sitio
—`Destino()`— decide a cuál ir, para que el Tick no repita la escalera tres
veces:

| Estado | Brazo | FOV | Offset |
|---|---|---|---|
| Cadera, sin arma | 400 | 90 | (0, 0, 0) |
| **Arma fuera, sin apuntar** | **300** | **80** | **(0, 35, 15)** |
| Apuntando | 220 | 65 | (0, 50, 30) |

El orden de las comprobaciones importa: apuntando el arma SIEMPRE está fuera,
así que preguntar antes por `bArmaFuera` dejaría el zoom sin aplicarse nunca.
`SetWeaponReady` también enciende el Tick, porque ahora sacar el arma mueve la
cámara y no solo la rotación.

Verificado en PIE: 400/90 en reposo → 220/65 apuntando → **300/80 al soltar el
botón con el arma en la mano** → 400/90 al enfundar.

## Tres animaciones nuevas para el enemigo

`A_Astronaut_Fire` (8 fotogramas), `_Hit` (12) y `_Alert` (16) viven en
`Animations/Combat/`. Se generan en `Art/Scripts/enemigo_animaciones.py`.

**Se construyen SOBRE la pose de guardia, no sobre el reposo.** El script lee la
guardia evaluando `A_Aim` en su primer fotograma y escribe cada clave como un
delta sobre ella, con el primer y el último fotograma a delta cero. Así el
desvío entre el primer fotograma y el último es **0,00 cm en las tres**, y el
montaje entra y sale sin salto.

| Clip | Qué es | Recorrido de la muñeca |
|---|---|---|
| `A_Fire` | retroceso: dos fotogramas de golpe, seis de vuelta | 6,7 cm |
| `A_Hit` | respingo, con la cabeza llegando un fotograma tarde | 15,5 cm |
| `A_Alert` | se yergue y gira la cabeza hacia ti | 7,4 cm |

Los ganchos que las disparan son de C++ y por evento, no por temporizador:
`AEnemyBase::BP_OnFired()` salta **solo cuando el tiro sale** (con el arma
caliente `Fire` devuelve false, y un retroceso sin disparo se lee como un
fallo), y `SetTarget` dejó de ser inline para avisar a `BP_OnTargetChanged`
**solo cuando el blanco cambia de verdad**: el controlador llama a `Enganchar`
repetidamente mientras te ve, y sin esa guarda el gesto saltaría en bucle. El
respingo se engancha al `OnHealthChanged` que ya existía.

Verificado en PIE sobre un enemigo quieto: el disparo mueve la mano **38,9 cm**
y vuelve a **0,1 cm** de donde estaba; el impacto, 42,3 cm.

### Dos cosas que conviene saber antes de medir animación

- **Un esqueleto que no se renderiza no refresca sus huesos.** Con el jugador a
  9000 cm, `get_socket_transform` del enemigo devolvía el mismo número una y
  otra vez y parecía que no se reproducía nada. Hay que tener al bicho en
  cámara para medirle los huesos.
- **`editor_play_simulate()` no es jugar.** Las variables del AnimBP se leían
  en su valor por defecto. Para medir hay que arrancar PIE de verdad.

### Lo que esto deja abierto

- **El enemigo no sostiene la pose de guardia.** `bWeaponReady` se calcula en
  `BlueprintUpdateAnimation`: para el jugador sale del `UEquipComponent` y
  funciona, pero la rama del enemigo —un cast a `EnemyBase` y su `GetTarget`—
  **no se ejecuta nunca**. Comprobado poniendo un `true` fijo en esa rama: el
  enemigo seguía leyendo falso con el AnimBP actualizándose (`Speed` 160).
  El cast no prende desde el DSL. Las tres animaciones nuevas sí se ven, porque
  son poses absolutas que ya incluyen la guardia; lo que falta es el reposo
  armado entre montaje y montaje.
- **Las firmas de función de un Animation Blueprint no se pueden editar por
  DSL** (`[signature-edit-failed]`), así que la vía de empujar el dato con una
  función `PonerArmaLista(bool)` está cerrada por ahora.

## Menú principal, opciones y pausa

Hasta ahora el juego arrancaba directamente en el sandbox. Ya hay la cadena
completa que lleva cualquier juego: menú → partida → pausa → vuelta al menú.

| Asset | Qué es |
|---|---|
| `Maps/L_MainMenu` | nivel vacío; su World Settings apunta a `BP_MainMenuGameMode` |
| `Core/BP_MainMenuGameMode` | en `BeginPlay` crea `WBP_MainMenu` y libera el ratón |
| `UI/Menu/WBP_MainMenu` | título, subtítulo y JUGAR / OPCIONES / SALIR |
| `UI/Menu/WBP_Options` | resolución, modo de ventana, calidad, límite de FPS, V-Sync y sensibilidad |
| `UI/Menu/WBP_PauseMenu` | REANUDAR / OPCIONES / MENÚ PRINCIPAL / SALIR |
| `Core/BPSG_Ajustes` | `USaveGame` con la sensibilidad del ratón |
| `Input/Actions/IA_Pause` | **Escape** y **P**, en `IMC_Default.DefaultKeyMappings` |

`EditorStartupMap` y `GameDefaultMap` pasan a `L_MainMenu`.

**Las opciones gráficas no se inventan: las lleva `UGameUserSettings`.** La
calidad va por `SetOverallScalabilityLevel`, el V-Sync por `SetVSyncEnabled` y
el tope de fotogramas por `SetFrameRateLimit`. Solo la resolución necesita
consola (`r.setRes <ancho>x<alto>[f|wf|w]`), porque el modo de ventana y el
tamaño van juntos en ese comando.

Detalle que sale gratis: **«Sin limite» convertido a entero da 0**, que es
exactamente lo que `SetFrameRateLimit` entiende por sin tope. No hace falta un
caso aparte.

**La sensibilidad se guarda en `BPSG_Ajustes`, no en `GameUserSettings`.** Ese
objeto es del motor y no tiene un campo para eso; meterlo a la fuerza en una
variable de consola se pierde al cerrar.

### La pausa recuerda su panel

`BP_ThirdPersonCharacter` tiene una variable `PanelPausa`. Escape lo crea si no
existe y lo cierra —despausando y devolviendo el ratón al juego— si ya está.
Sin esa variable, pulsar Escape dos veces apilaba dos menús de pausa.

### Los botones llevan el marco del proyecto

El estilo de serie de Slate es un rectángulo gris que no pega con nada.
Los nueve botones de los tres menús comparten un `ButtonStyle` hecho con
`T_UI_Panel` en modo `Box` con `margin` 0,25 —el mismo 9-slice que los paneles
del inventario—, con tres tintes: reposo, encima (más claro) y pulsado (más
oscuro). El tinte **multiplica** la textura, que es la lección de siempre de
este proyecto.

### Comprobado en PIE

| Caso | Resultado |
|---|---|
| Arrancar el proyecto | sale `L_MainMenu` con el menú puesto |
| El menú sobre el skybox | título, subtítulo y tres botones con su marco |
| Abrir OPCIONES | panel con los seis controles y sus valores leídos del motor |
| Los desplegables | 1920x1080 / Ventana / Alto / 120 rellenados solos |

### Lo que el menú deja abierto

- **Ningún botón se ha pulsado con el ratón.** Los grafos están verificados y
  el panel se abre llamando al widget, pero el `LocalPlayer` no se alcanza
  desde Python y no se puede inyectar input de Enhanced Input.
- **El modo de ventana no se lee al abrir**, solo se escribe al aplicar: el
  desplegable sale siempre en el mismo sitio aunque el juego esté en otro modo.
- **No hay opciones de audio**, porque no hay audio en el proyecto.
- **La sensibilidad se guarda pero nadie la usa todavía**: falta multiplicarla
  en el input de cámara.

## La escena estaba a oscuras: dos luces estáticas sin construir

El astronauta salía casi negro en todas las capturas de PIE, y llevaba varias
tandas anotado como cabo suelto. No era el material ni la animación: el
`DirectionalLight` y el `SkyLight` del sandbox eran **estáticos y sin
iluminación construida**, así que no aportaban nada a un personaje que se mueve.

| Actor | Antes | Ahora |
|---|---|---|
| `DirectionalLight` | intensidad 10, **estacionaria** | 7,0, **móvil**, color (255, 250, 240), rotación pitch −38° yaw −55° |
| `SkyLight` | estacionaria, sin construir | **móvil**, intensidad 1,6, escena capturada una vez |

Con eso el personaje se lee y los cubos proyectan sombra, visto en la captura.

**Ojo con `real_time_capture`.** Encenderlo sin un `SkyAtmosphere`, una nube
volumétrica o una malla de cielo marcada `IsSky` pinta un aviso rojo en
pantalla y captura negro: la luz de cielo no tiene de dónde sacar color. Se
probó encendido y el aviso salía en todas las capturas de PIE; quedó apagado,
con una captura única al guardar.

**Y una trampa de medida que conviene no repetir: `CaptureEditorImage` NO sigue
a la cámara de la partida.** En las capturas del sandbox la vida bajaba de 100 a
59 mientras el encuadre no se movía ni un píxel: lo que sale es el visor del
editor con el HUD encima. Para juzgar el encuadre del juego hace falta una
captura de la ventana (`app_screenshot`) o jugar.

## La cámara se metía dentro del personaje

Reportado con una captura en la que **el guante llenaba la esquina** y el resto
del cuerpo quedaba fuera de cuadro. No era el encuadre escrito: medido en PIE,

| Medida | Valor |
|---|---|
| Brazo de cámara pedido | 230 cm |
| **Distancia real cámara → personaje** | **147,6 cm** |

El `SpringArm` lleva prueba de colisión, y al acercarse a una caja acorta el
brazo. El problema es que **el desplazamiento lateral no se acorta con él**: a
147 cm el semiancho del cuadro es 99 cm, así que 45 cm de offset son el 45% y
el personaje se va al borde. Cuanto más se arrima la cámara, peor el encuadre,
justo al revés de lo que se querría.

Se corrige por los dos lados:

| | Antes | Ahora |
|---|---|---|
| `SocketOffsetAim` | (0, 45, 8) | **(0, 28, 10)** |
| `SocketOffsetReady` | (0, 32, 6) | **(0, 20, 8)** |
| `ProbeSize` del brazo | 12 (el de serie) | **5**, puesto en `Resolver()` |

Con 28 de offset, incluso con el brazo acortado a 147 el personaje queda al 28%
del centro, dentro del cuadro. La sonda de 5 cm hace además que el brazo ceda
solo ante geometría de verdad y no ante un roce.

**La medida que lo delató no fue la captura, fue la distancia.** A ojo parecía
un problema de offset; el número dijo que el brazo valía 147 cuando se había
pedido 230, y eso cambia el diagnóstico entero.

## Pase de optimización: las texturas del blaster

Las cinco texturas del blaster placeholder entraban a **4096²**. Para un arma
de 22 cm en pantalla eso es memoria tirada.

| | Antes | Ahora |
|---|---|---|
| `T_Blaster_*` (5 texturas) | 4096², sin tope | tope **2048** |
| VRAM estimada | ~109 MB | ~27 MB |

Va en `MaxTextureSize` y no reimportando: **el fuente se queda intacto**, que
es la regla 1 del proyecto, y subirlas otra vez el día que haga falta es
cambiar un número.

Las texturas de planeta de 8K **no se tocaron**: no están en el registro de
assets bajo `/Game/SpaceMount` y hay que localizarlas a mano en
`Contenido planetas pruebas`. Sigue pendiente.

## Con un panel abierto no se dispara

El clic izquierdo llegaba a `IA_Fire` estuviera la mochila abierta o no, así
que se disparaba a través del inventario, del cofre, del banco y de la pausa.
Lo mismo el clic derecho, que además desenfundaba.

**La señal es el ratón suelto, no el widget.** Los cuatro paneles ya hacen lo
mismo al abrirse —`bShowMouseCursor` a cierto y `SetInputMode_GameAndUIEx`— y
lo deshacen al cerrarse, así que `IA_Fire` e `IA_Aim` preguntan por esa bandera
y no por «¿hay un `WBP_InventoryTest` en pantalla?». Preguntar widget por
widget obligaría a tocar el personaje cada vez que aparezca un panel nuevo.

**El `Completed` de `IA_Aim` NO se condiciona.** Si el panel se abre mientras
mantienes el botón derecho, soltar tiene que devolver la cámara igualmente; con
el guarda puesto ahí, el zoom se quedaría clavado.

| Caso probado en PIE | `bShowMouseCursor` |
|---|---|
| Sin menú | **falso** → dispara |
| Mochila abierta | **cierto** → no dispara |
| Mochila cerrada otra vez | falso → vuelve a disparar |
| Banco de trabajo | cierto (lo pone `WBP_Crafting.Abrir`) |

## El physics asset de un cuerpo por hueso: intentado y revertido

`SK_Astronaut_PhysicsAsset` son **dos cápsulas**, no un cuerpo por hueso, y eso
estaba anotado como cabo suelto desde el bloque 2. Se intentó rehacerlo y **no
salió**; queda aquí lo medido para no repetir el camino.

**Por qué eran dos y no veinte.** No era un capricho del generador: medidas las
transformadas de la pose de referencia, **el esqueleto está en metros**, no en
centímetros.

| Hueso | Posición local |
|---|---|
| `pelvis` | z = **0,95** |
| `hand_r` | y = −0,27 |
| `foot_r` | y = −0,38 |

Con `Min Bone Size` en 20 —veinte **centímetros**, que en ese espacio son veinte
metros— ningún hueso pasaba el filtro salvo los dos que acumulan todo. Es la
misma rareza que obliga a escribir el agarre del blaster en décimas.

**Lo que se probó.** Desde el editor de physics asset, `Min Bone Size` a 5 y
`Create Body for All Bones` marcado: salen **28 cuerpos, 28 cápsulas y 27
restricciones**, con la jerarquía entera (`root`, `pelvis`, las tres vértebras,
clavículas, brazos, manos, dedos, cuello, cabeza y las dos piernas).

**Y aun así no sirve.** Las cápsulas se dimensionan desde los vértices, que sí
están en centímetros, de modo que salen unas 100 veces de más respecto al
espacio del esqueleto: el personaje desaparece dentro de una burbuja. Medido
trazando contra ocho huesos conocidos:

| | 2 cápsulas (antes) | 28 cuerpos | 28 sin vértices de hijos |
|---|---|---|---|
| Huesos acertados de 8 | 1 | **2** | 2 |
| Distancia del impacto al hueso | — | **51-79 cm** | 66-89 cm |

Un impacto a 70 cm del hueso significa que el láser **acierta a medio metro del
cuerpo**: peor que las dos cápsulas, porque regala disparos que visualmente
fallan. Por eso se revirtió con `git checkout` y el asset queda como estaba.

**El arreglo de verdad es reexportar el personaje en centímetros**, y tiene
radio de explosión: invalidaría las nueve animaciones, las tres muertes
horneadas, el `HandGripTransform` escrito en décimas y la compensación de
−92,6° del `HelmetSocket`. No es un retoque; es una tanda entera.

**Nada de esto afecta al daño por zona**, y esa es justo la razón de que
`GetZoneMultiplierForShot` mida la distancia de cada hueso al segmento del
disparo en vez de fiarse de `Hit.BoneName`. Sigue dando 62,5 en la cabeza y 15
en el antebrazo con el asset viejo puesto.

## Hecho: el personaje ya está en centímetros

El apartado anterior acaba diciendo que el arreglo de verdad es reexportar en
centímetros y que es una tanda entera. Es esta.

### Dónde estaba el ×100, medido y no supuesto

El `.blend` nunca tuvo la culpa: escena métrica, `scale_length` 1, armature a
escala 1, personaje de 1,7576 m. Lo que lo metía era el **exportador FBX de
Blender**, que aplica el factor metros-a-centímetros a la transformada del
**objeto** armature. Unreal lo importa como escala del hueso `root` y de ahí lo
hereda todo:

| Medido en la pose de referencia | Antes |
|---|---|
| Escala de componente de `root`, `pelvis`, `head`, `hand_r` | **100** en los cuatro |
| `pelvis` en local | 0,95 (metros) |
| Alto de la malla | 175,76 cm (correcto, por la escala heredada) |

**Tres salidas que no funcionan**, probadas una por una porque ninguna da error:

| Intento | Resultado |
|---|---|
| `apply_scale_options='FBX_SCALE_ALL'` en el export | escala del root sigue en **100** |
| `convert_scene_unit=True` en el import | 100 |
| `import_uniform_scale=100` | **10000**: multiplica la escala del root, no la hornea |

### Lo que sí funciona

Escalar los **datos** ×100 en Blender y cancelar con `global_scale=0.01` el ×100
que el exportador aplica siempre. Eso deja el FBX con las coordenadas ya en
centímetros y el nodo a escala 1.

**El `.blend` se queda en metros y no hay una segunda versión.** El escalado
ocurre en memoria dentro de `Art/Scripts/export_cm.py`, justo antes de exportar,
así que las dos versiones no pueden divergir: no hay segunda versión que
mantener. Y el rig del retrato, las luces de Cycles y el ragdoll siguen en las
unidades en las que se ajustaron.

Tres detalles del escalado que cuestan una ronda cada uno:

- **Los huesos conectados comparten punto.** Mover la cabeza de un hijo arrastra
  la cola del padre, así que escalar en sitio multiplica **una vez por nivel de
  profundidad**: medido, `spine_03` salía a 12800 en vez de 128. Hay que tomar la
  foto de todos, desconectar, escribir y reconectar.
- **Las curvas de posición también se escalan.** `pose_bone.location` va en
  unidades del armature; con el reposo ×100 las claves viejas moverían la
  centésima parte. Son 36 curvas. Las rotaciones no se tocan: son invariantes a
  la escala.
- **Malla y armature no se escalan por objeto.** La malla cuelga del armature,
  así que poner los dos a escala 100 da ×10000 en la malla. Se escalan los
  vértices y los huesos de edición, que es inequívoco.

### Lo que hubo que reimportar y retocar

La malla y **las 18 animaciones**, cada una a su subcarpeta y con su nombre
exacto, para que `replace_existing` las sustituya en su sitio y el AnimBP, los
montajes y el BlendSpace sigan apuntando a ellas. Se conservaron solos el
material (`M_Astronaut_Body`), el esqueleto y las duraciones.

**El agarre del arma deja de ir en décimas.** Con la mano a escala 1, lo que
antes multiplicaba el padre hay que escribirlo entero:
`HandGripTransform` pasa de `(0,0205, −0,148, 0,0458)` a
**`(2,05, −14,811, 4,578)`** en los dos Blueprints de arma. La rotación y la
escala no cambian.

**Ojo con el láser enemigo: hereda del blaster.** Al multiplicar los dos en
bucle, el segundo leyó el valor ya corregido del padre y salió a `(205, −1481,
458)`. Se fija explícito.

**El casco y su socket no hubo que tocarlos.** `HelmetSocket` sigue dando
rotación de mundo 0 y ahora escala **1**, así que la compensación de −92,6° y el
`SetWorldScale3D(1,1,1)` siguen valiendo tal cual.

### El physics asset, por fin

Generado con los valores **por defecto** —sin forzar `Create Body for All Bones`
ni bajar `Min Bone Size`—: **16 cuerpos y 15 restricciones**. El filtro de serie
descarta dedos y puntas de pie, que es lo que debe hacer.

| Trazo contra 8 huesos conocidos | 2 cápsulas | 28 forzados | **16 en cm** |
|---|---|---|---|
| Huesos acertados | 1 | 2 | **4** |
| Distancia del impacto al hueso | — | 51-89 cm | **11-35 cm** |

Los cuatro que no aciertan devuelven el **hueso vecino** (cuello → `spine_03`,
antebrazo → `upperarm_r`), no un hueso del otro lado del cuerpo. Y 11-35 cm es
la anchura real de un cuerpo: el láser acierta donde se ve que acierta.

### Comprobado en PIE

| Caso | Resultado |
|---|---|
| Zonas de daño | cabeza **2,5**, cuello **1,8**, torso 1,0, muslo 0,75, antebrazo 0,6 |
| Distancia del arma al hueso de la mano | **15,64 cm**, escala 0,9 |
| Desenfundar y disparar | los dos `true` |
| Casco | escala **1**, a 0,0 cm del hueso `head` |
| Muertes | salen las variantes, pelvis **57,5** y **33,6** |
| Duraciones de los 18 clips | iguales (Walk 1,333 s, Run 1,000, DeathKnees 2,833) |

Las muertes quedan **2,2 cm más altas** que los números viejos de este documento,
y es la cápsula, no la animación: el personaje de pie flota lo mismo.

**El cuello ya no cuenta como crítico.** Estaba anotado como cabo suelto: con
las dos cápsulas, un tiro al cuello quitaba 62,5 en vez de 45. Ahora da 1,8.

### El pase de tester tras pasar a centímetros

Reexportar el personaje toca el esqueleto de todo lo que lo usa, así que el
pase repasa los cuatro bloques enteros, no solo lo que cambió. Todo en PIE en
`L_TestSandbox`, llamando a las funciones por su camino real.

| Sistema | Comprobación | Resultado |
|---|---|---|
| Mochila | recoger los 12 pickups del mapa | 40 casillas, 10 ocupadas, **53,2 kg** |
| Barra rápida | teclas 3, 7, 9, 1 | ranuras **2, 6, 8, 0** |
| Barra rápida | ciclar +1 y luego −9 | vuelve a la misma ranura |
| Cofres | capacidad de los tres | **24 / 16 / 8**, con botín en los tres |
| Cofres | `TransferSlotTo` cofre → mochila | saca **3**, la mochila pasa de 55 a 58 |
| Crafteo | kit de parches a mano | Chatarra **16 → 14**, kits **3 → 4** |
| Crafteo | placa de circuito sin banco | **`false`**, y no gasta nada |
| Crafteo | la misma en el banco | Cristal **6 → 4**, placas **0 → 1** |
| Crafteo | baliza bloqueada | `false` |
| Crafteo | recetas listadas | **3** a mano, **6** en el banco |
| Arma | empuñar y desenfundar | ranura 2, `IsDrawn` cierto |
| Arma | sitio en la mano | **15,64 cm** del hueso, escala 0,9 |
| Cámara | los tres encuadres | 320/80 → **230/68** → 320/80 |
| Arma | sobrecalentamiento | 10 disparos salen, **11 a 13 no**, tras 5 s vuelve |
| Zonas | con el daño base de 25 | cabeza **62,5**, torso 25, pantorrilla 18,8, antebrazo **15** |
| Enemigo | al morir | **3 pickups** en el suelo |
| IA | blanco y encare | a 652 cm, **0,0° de desvío** |
| IA | daño recibido | el enemigo bajó al jugador a **24 / 100** solo |
| Muerte | aplicar 500 de daño | 0 de vida, `MOVE_NONE` |
| Reaparición | a los 3 s | **100 de vida**, `MOVE_WALKING`, mismo peón |
| Reaparición | la mochila | **11 casillas** antes y después |
| Menú | `L_MainMenu` en PIE | arranca con el ratón libre |

**Lo que este pase NO cubre.** La sesión de Windows estaba bloqueada, así que no
hubo ratón ni teclado de verdad: ningún botón se pulsó y las teclas se
ejercieron llamando a las funciones del Blueprint. Tampoco se miró el HUD a
tamaño real en esta tanda, aunque sí en la captura de antes del pase.

## «No me deja mover al personaje ni nada»

El informe era que no respondía nada. El camino de control estaba **entero**, y
conviene dejar escrito que se comprobó eslabón a eslabón, porque es justo lo que
uno supone roto:

| Eslabón | Estado |
|---|---|
| Peón poseído por `BP_ThirdPersonPlayerController` | sí |
| Tick del controlador y del peón | los dos encendidos |
| `IMC_Default` añadido en `BeginPlay`, prioridad 0 | sí |
| Teclas en `DefaultKeyMappings` | **31**, con `IA_Move` en sus 9 bindings |
| Andar, esquivar y saltar con `AddMovementInput` | se mueve y aterriza |
| Botón JUGAR del menú | `OpenLevel("L_TestSandbox")`, correcto |

Eran **dos cosas distintas**, ninguna del input.

**La primera es de quien escribe esto: el editor se quedó en `L_MainMenu`.** La
tanda anterior terminó con ese mapa cargado, así que al darle a Play salía el
menú, donde no hay personaje que mover y todo se hace con el ratón.
`EditorStartupMap` vuelve a `L_TestSandbox`; `GameDefaultMap` se queda en el
menú, que es lo correcto para el juego empaquetado.

**La segunda es real y se mide.** Con el personaje quieto en el sandbox:

```
100 ×25   ...nadie te ha visto todavía
95 69 59 53 45 40 34 24 20 12 0M   ...te encuentran y te matan en 20 s
```

Mueres, reapareces en el `PlayerStart` — y los tres enemigos **siguen ahí, a
siete metros y apuntando**, porque `ReposicionarEnCombate` los llevó hasta ti y
la reaparición no los mueve. Volvías a morir antes de dar un paso.

### La gracia al reaparecer

`UHealthComponent::SetInvulnerableFor(Segundos)` e `IsInvulnerable()`. Es una
marca de tiempo que se compara, **sin Tick**, y la comprobación vive en
`HandleAnyDamage`: el único sitio por el que pasa el daño. Una inmunidad escrita
en el controlador se la saltaría cualquier fuente de daño nueva.

Va **después** de la guarda del cadáver y **antes** de tocar la vida, así que un
disparo durante la gracia no cuenta para nada: ni baja la barra, ni suena
`BP_OnDamaged`, ni cuenta como acierto.

`SetInvulnerableFor` toma el **máximo** con lo que ya hubiera, para que dos
gracias solapadas no acorten la primera: morir dos veces seguidas no puede
dejarte con menos protección que una.

`RespawnGrace` (3 s, `EditDefaultsOnly`) se aplica en `Reaparecer()`.

| Comprobado en PIE | Resultado |
|---|---|
| Al reaparecer | vida 100, **inmune**, `MOVE_WALKING` |
| 40 de daño dentro de la gracia | vida **100**: no entra |
| 40 de daño pasada la gracia | vida **60** |
| El bucle completo con los enemigos vivos | `0M 0M 0M` → **`100i 100i 100i`** → 100 100 100 → 92 |

La gracia arregla el morir-al-volver; no hace fáciles a tres enemigos. Pasado
ese margen siguen bajándote de 100 a 0 en unos 20 segundos.

### Dos trampas de medida de esta tanda

- **`StartPIE` justo después de `load_level` no arranca nada** y no da error:
  devuelve nulo y `is_in_play_in_editor()` sigue en falso. Hay que dejar asentar
  el nivel, o usar `LevelEditorSubsystem.editor_request_begin_play()`.
- **Medir al jugador sin mirar si está muerto no dice nada.** La primera lectura
  dio `AddMovementInput` → 0 cm y parecía que el movimiento estaba roto: estaba
  muerto, con `MOVE_NONE`. Antes de culpar al input, comprobar `IsDead`.

## La gravedad ya sale del cuerpo celeste

El Bloque 1b llevaba tandas anotado como «falta crear `DA_Luna` y enchufarlo al
GameMode». Al ir a hacerlo apareció que el cabo suelto era **más grande de lo que
decía la nota**: no es que faltara el asset, es que **no había dónde ponerlo**.

`GlobalDefaultGameMode` es `BP_ThirdPersonGameMode`, y ese Blueprint heredaba de
`AGameModeBase` **a secas**. `ASpaceMountGameModeBase` estaba compilado desde
hacía tandas y **no lo usaba nadie**: la propiedad `CelestialBody` no existía en
ningún GameMode del proyecto, así que la regla 5 no se podía cumplir aunque se
creara el asset.

### Reparentar, no crear un GameMode nuevo

`BP_ThirdPersonGameMode` pasa a heredar de `ASpaceMountGameModeBase`. Se eligió
reparentar y no hacer un `BP_SpaceMountGameMode` porque ese Blueprint es el que
apuntan el `.ini` y los mapas, y lleva puestos el peón, el controlador y el HUD;
uno nuevo obligaría a reapuntarlo todo para no ganar nada.

Es seguro porque **las dos clases tienen el mismo padre**, `AGameModeBase`.
Comprobado antes y después:

| | Antes | Después |
|---|---|---|
| Padre | `Engine.GameModeBase` | **`SpaceMount.SpaceMountGameModeBase`** |
| `DefaultPawnClass` | `BP_ThirdPersonCharacter_C` | igual |
| `PlayerControllerClass` | `BP_ThirdPersonPlayerController_C` | igual |
| `HUDClass` | `HUD` | igual |

**`Blueprint` no expone `parent_class` desde Python**; se reparenta con
`BlueprintEditorLibrary.reparent_blueprint(bp, clase)`, y
`can_reparent_blueprint` **exige la clase nueva como segundo argumento**, no
vale con el Blueprint solo.

### `DA_Luna` lleva los números que ya estaban ajustados

El asset no es una ocasión para retocar el tacto: copia lo que había en el CDO
del personaje, para que enchufarlo no cambie nada y el cambio se pueda juzgar
por sí mismo.

| Campo | Valor | De dónde sale |
|---|---|---|
| `BodyID` | `Moon` | clave canónica, como `ItemID` |
| Gravedad | **1,62 m/s²** | la ficha real; da −162 cm/s² exactos |
| `JumpZVelocity` | **175** | el que tenía `BP_ThirdPersonCharacter` |
| `AirControl` | **0,15** | el mismo |
| Frenado en caída / velocidad límite | 0 / 0 | en vacío nada te frena |

`L_TestSandbox` pasa a tener `bGlobalGravitySet` en **falso**: el mapa ya no
declara gravedad ninguna y la escribe el GameMode en `BeginPlay`.

### Comprobado en PIE

| Caso | Resultado |
|---|---|
| El GameMode en partida | `BP_ThirdPersonGameMode_C`, y **es** un `SpaceMountGameModeBase` |
| Cuerpo leído | **`DA_Luna`**, 1,62 m/s² |
| Gravedad del mundo | **−162**, puesta por el GameMode y no por el mapa |
| Peón | salto 175, control aéreo 0,15, `GravityScale` **1,0** |
| Altura del salto medida | **94,5 cm** |
| La misma por teoría, `v²/2g` | **94,5 cm** |
| Ese impulso en la Tierra | 15,6 cm |

Que lo medido y la teoría coincidan **al decimal** es la prueba de que la
gravedad es la del asset y de que nadie la está multiplicando por otro lado:
era justo el riesgo de tocar `GravityScale` a la vez, que la regla prohíbe.

### Los otros tres cuerpos, creados vacíos

Marte, Fobos y la Tierra ya existen en `Core/` junto a `DA_Luna`, pero **solo con
lo que es un hecho**: el identificador, el nombre y la gravedad publicada. El
salto y el control aéreo se quedan sin tocar a propósito — son tacto, y el tacto
se ajusta jugando, no se deriva de la gravedad.

| Asset | `BodyID` | m/s² | Gravedad de mundo | Fracción de g |
|---|---|---|---|---|
| `DA_Luna` | `Moon` | 1,62 | −162 | 0,165 |
| `DA_Marte` | `Mars` | 3,72 | **−372** | 0,379 |
| `DA_Fobos` | `Phobos` | 0,0057 | **−0,57** | 0,00058 |
| `DA_Tierra` | `Earth` | 9,81 | **−981** | 1,000 |

**«Vacío» no es cero: es el valor por defecto de la clase**, y conviene saberlo
antes de enchufar uno. Los tres nacieron con **salto 700 y control aéreo 0,35**,
que es lo que declara `UCelestialBodyDataAsset` en C++. Es mejor que cero —con
salto 0 el personaje no saltaría y nada daría error, porque el GameMode escribe
lo que le den—, pero no es jugable en ninguno de los tres:

| Cuerpo | Altura del salto con los 700 de serie |
|---|---|
| Marte | 6,6 m |
| Tierra | 2,5 m |
| **Fobos** | **4,3 km** |

En Fobos esos 700 cm/s son ya dos tercios de la velocidad de escape (~1.100
cm/s): con el asset tal cual, saltar es irse. Por eso los tres quedan **sin que
nadie los referencie** — comprobado en el registro: `DA_Luna` es el único con
referencias, y solo desde `BP_ThirdPersonGameMode`. Son esqueletos inertes hasta
que su capítulo tenga mapa y alguien ajuste el tacto jugando.

### Lo que esto deja abierto

- **El salto y el control aéreo de los tres nuevos están sin ajustar.** Llevan el
  defecto de la clase, no un número pensado para ese cuerpo. Enchufar uno sin
  tocarlos da los saltos de la tabla de arriba.
- **`BP_Astronaut` sigue con salto 420 y control aéreo 0,05** en su CDO, que no
  coincide con el jugable. Ya no importa para la gravedad —el GameMode le
  aplicaría el perfil al poseerlo—, pero si alguien lo usa fuera del GameMode
  saltará distinto.
- **Nadie lee la gravedad todavía salvo el movimiento.** `GetGravityInEarthG`
  está para el jetpack y la UI y no lo llama nadie.

## El skybox, la chapa del enemigo y el bloque del arma

### El skybox: seis planos, y las estrellas aparte

El cubemap que dejó el usuario ya estaba importado en
`Contenido_planetas_pruebas/skybox/sky_Box/` como seis texturas sueltas. Se
montan como **seis planos** de `/Engine/BasicShapes/Plane` alrededor del mapa,
en `Content/SpaceMount/Environment/Skybox/`, con `M_Skybox_Face` (dominio
**sin iluminación**, a dos caras) y una instancia por cara.

| Cara | Actor | Posición | `unreal.Rotator(roll, pitch, yaw)` |
|---|---|---|---|
| bottom4 | `SKY_Suelo` | (0, 0, −S) | (0, 0, 0) |
| top3 | `SKY_Techo` | (0, 0, +S) | (180, 0, 0) |
| front5 | `SKY_Frente` | (+S, 0, 0) | (0, 90, 0) |
| back6 | `SKY_Fondo` | (−S, 0, 0) | (0, −90, 0) |
| right1 | `SKY_Dcha` | (0, +S, 0) | (90, 0, 0) |
| left2 | `SKY_Izda` | (0, −S, 0) | (−90, 0, 0) |

`S` son 30.000 cm y la escala es **606**, que es `2S/100 × 1,01`: ese **1 % de
solape es lo que mata las costuras**. Las seis texturas pasan además a
`TA_CLAMP`, porque con repetición el borde se refleja y la junta se ve.

**El otro asset del skybox no se puede usar.** En la carpeta gemela con espacios
(`Contenido planetas pruebas`) hay un `SpaceSB`, y el motor **no lo lee**: un
`scan_paths_synchronous(force_rescan=True)` sobre esa ruta devuelve cero assets.
No es que falte un paso: esa carpeta está rota. Las seis caras buenas son las de
`Contenido_planetas_pruebas`, con guiones bajos.

#### «Se ve muy borroso»: no era el import, eran 512 píxeles

El usuario lo reportó y la medida lo confirmó: los seis `.exr` de origen son de
**512×512**. Una cara de cubo cubre 90°, así que para que se vea nítida a pantalla
completa harían falta unos 1.920 píxeles por cara. **Ningún ajuste de import
arregla eso**; subir el `MaxTextureSize` o quitar la compresión no inventa
detalle que no está.

La salida es añadir el detalle fino aparte: `T_Stars`, un campo de estrellas
**generado por script** a 2048² que se repite, multiplicado por `TilingEstrellas`
y **sumado** al nebuloso de la cara. Sumado y no mezclado: una estrella es luz
*encima* del fondo, no un trozo del fondo cambiado de color. El generador es
`Art/Source/Skybox/` — 9.000 estrellas tenues con brillo de ley de potencia,
55 gigantes con halo, cuatro tonos y envoltura para que teja.

### La chapa del enemigo: `?` antes de `!`

`AEnemyBase` lleva un `UWidgetComponent` en espacio de **pantalla**
(`WBP_EnemyStatus`) con el icono de alerta, la barra de sospecha y la de vida.
La vida se oculta sola cuando está llena: una barra al 100 % sobre cada enemigo
es ruido.

El estado es un enum de tres, `EEnemyAwareness`, y un delegado
`OnAwarenessChanged(Estado, Fraccion)`.

| Estado | Qué se ve |
|---|---|
| Tranquilo | nada |
| Sospecha | **`?`** que se va encendiendo, con la barra al nivel de sospecha |
| Alerta | **`!`** ámbar a plena opacidad |

**La percepción ya no engancha al recibir el estímulo.** `AlPercibir` solo
registra; quien decide es `ActualizarSospecha`, un temporizador a 12 Hz que sube
`(Paso / DetectionTime)` con ganancia de **0,55 a 1,9 según la cercanía** y baja
`Paso / ForgetTime`. Con el enganche en el estímulo no había ventana de
sospecha: el enemigo pasaba de no verte a dispararte, así que **no había
momento en el que pintar el `?`**.

Dos detalles que costaron:

- **`Soltar()` tiene que recortar la sospecha a 0,6.** Sin eso, el siguiente
  tic de 12 Hz la encontraba todavía en 1,0 y volvía a enganchar al instante.
- **El delegado solo se emite si algo cambió de verdad** (de estado, o la
  fracción más de 0,01). Si no, son doce avisos por segundo por enemigo.

`ICombatPoseInterface` (en `Core/`) existe para el cabo suelto de la pose de
guardia del enemigo: `ABP_Astronaut` no puede castear a `AEnemyBase` desde el
DSL, y una interfaz sí se puede llamar con `(message ...)`. **La interfaz está
compilada y el enemigo la implementa, pero el AnimBP todavía no la llama.**

### El bloque del arma: balas, nombre y humo

La esquina del arma ya no es solo la silueta:

| Widget | Qué es |
|---|---|
| `BalasText` | **10 / 10**, fuente 30 en negrita; blanco, **ámbar a 3 o menos** y rojo al sobrecalentar |
| `NombreArmaText` | el nombre del arma, leído del catálogo |
| `Humo1-3` | tres bocanadas que suben y se desvanecen mientras está caliente |

El arma se llama **Pottercrull**: se cambió el `DisplayName` de
`DA_PistolaLaser`, no el `ItemID`, que sigue siendo la clave canónica de recetas
y guardado. Por eso el aviso del suelo pasó a decir «Recoger Pottercrull» **sin
tocar nada más**: el nombre sale del ítem en los dos sitios.

El humo se mueve en el `Tick` del HUD, como el medidor de calor y por el mismo
motivo: el delegado solo avisa al empezar y al acabar el enfriado. `MoverHumo`
toma `Fraction(tiempo × 0,55 + desfase)` y con eso desplaza, escala y desvanece
cada bocanada; el desfase (0, 0,37, 0,68) es lo que hace que no vayan las tres
a la vez.

`MostrarArma` enciende y apaga los tres juntos, así que el nombre y las balas no
pueden quedarse en pantalla sin la silueta. Lo llaman `AlDesenfundar`,
`AlMorirJugador`, `AlReaparecer` y el `Construct`.

#### «No se pinta en partida»: era dónde miraba, no el juego

El bloque no aparecía en ninguna captura, y tampoco la silueta que ya existía
de antes. La maqueta del widget era correcta, así que parecía un fallo de
visibilidad en ejecución. Cuatro pasos para descartarlo, cada uno porque el
anterior no bastó:

1. **Forzar `MostrarArma true` en el `Construct`** — seguía sin verse.
2. **Buscar el widget vivo desde Python** — imposible:
   `unreal.WidgetBlueprintLibrary` **no está expuesto**, así que
   `GetAllWidgetsOfClass` no existe, y el HUD no cuelga de ninguna variable del
   peón ni del controlador.
3. **`PrintString` desde el DSL** — lo rechaza por posición: el tercer
   argumento cae en el pin `TextColor`.
4. **Usar el texto de vida como testigo**, que es lo único del HUD que sí se ve.
   Escribió **`C3 fin`**: el `Construct` llega entero y `MostrarArma` se ejecuta.

Con eso el fallo ya no podía ser el grafo, así que se midió la geometría: el
HUD se compone a **1912 × 1080** y el visor de PIE mide **1526 × 862**. El
bloque va al 87 % del alto — y en la ventana del editor **el tercio inferior
del visor queda detrás del navegador de contenido**. Confirmado subiendo los
seis widgets al ancla de arriba a la derecha: ahí se ven perfectamente, con la
silueta verde, `POTTERCRULL` y `10 / 10`. Devueltos después a su esquina.

**Regla: antes de dar por roto un widget anclado abajo, comprobar que esa parte
del visor se ve.** `shot showui` captura la ventana del editor entera, y ahí el
juego está parcialmente tapado por los paneles acoplados.

### Comprobado en PIE

| Caso | Resultado |
|---|---|
| Recoger la pistola con `RecogerDelSuelo` | ranura **0**, `HasEquippable` cierto |
| Desenfundar | `IsDrawn` cierto |
| Trece disparos seguidos | salen **10**, el 11, 12 y 13 los frena el calor |
| Tras 5,5 s | vuelve a disparar |
| Bloque del arma en partida | silueta **verde**, `POTTERCRULL`, **10 / 10** |
| Aviso del suelo tras el cambio de nombre | «Recoger **Pottercrull**» |
| Chapa del enemigo, sospecha 0,066 | **`?`** con la barra en el primer tramo |
| Chapa del enemigo, sospecha 1,0 | **`!`** ámbar sobre los dos enemigos |
| Olvidar al alejarse 9.000 cm | los tres vuelven a **Tranquilo** |

### Lo que esta tanda deja abierto

- ~~La pose de guardia del enemigo sigue sin prender.~~ **Resuelto**: no era el
  nodo de la rama sino un cast impuro que cortaba la cadena. Ver «La guardia del
  enemigo: era un cast impuro».
- ~~El inventario no se ha tocado en esta tanda.~~ **Hecho**: hover, resalte de
  destino, fantasma, aviso de recoger con marco e icono y cabeceras nuevas.
- **Quedan costuras tenues** en algunas juntas del skybox, y el terreno lunar
  se sigue viendo blanco quemado.
- **El `?` arranca muy apagado** (opacidad 0,35 al principio, por diseño). Si se
  quiere que se lea antes, subir el mínimo de la interpolación.

## El inventario más fluido, los avisos trabajados y la guardia del enemigo

### La casilla ya responde al ratón

Hasta aquí una casilla solo sabía estar marcada o no. El arrastre funcionaba
pero se sentía ciego: no se veía sobre cuál estabas, ni de cuál salía lo que
arrastrabas, ni dónde iba a caer.

| Gesto | Antes | Ahora |
|---|---|---|
| Ratón encima | nada | la celda crece a **1,06** y el borde se aclara |
| Arrastre encima de una celda | nada | crece a **1,12** y el borde pasa a **cian claro** |
| La celda de origen mientras arrastras | igual que siempre | **opacidad 0,34** |
| El fantasma bajo el ratón | clon a tamaño y opacidad normales | **1,12 de escala, 0,92 de opacidad** |

**El borde lo decide un solo sitio, `PintarBorde`.** Con tres estados sueltos
—marcada, ratón encima, arrastre encima— pintando cada uno por su cuenta,
sacar el ratón de una casilla marcada le borraba la marca. La prioridad es
arrastre > marcada > ratón encima > reposo, y `Rellenar` y `MarcarSeleccion`
pasan por ahí.

**El resalte se aclara hacia blanco, no se multiplica.** Los colores de familia
son oscuros a propósito (0,16/0,30/0,46 el recurso); multiplicarlos por 1,45 no
se nota. Un `LinearColorLerp` hacia blanco al 26% sí.

**Y la opacidad de la casilla de origen hay que devolverla a mano en los dos
finales posibles.** Fiarse del refresco no vale: soltar una casilla sobre sí
misma no cambia el inventario, así que no hay `OnInventoryUpdated` ni repintado,
y la celda se quedaría apagada para siempre. `OnDrop` la devuelve leyendo la
carga útil, y `OnDragCancelled` devuelve la suya.

### El aviso de recoger: marco, tecla e icono

Era un `TextBlock` suelto con `"[F]   {P}"` escrito dentro. Ahora es un bloque
compuesto, con el mismo marco de 9 cortes que los paneles del inventario:

```
PromptPanel (Border, T_UI_Panel en Box)
└ PromptFila (HorizontalBox)
  ├ TeclaBorde (Border ámbar) → TeclaText ("F" o "E", fuente 15 negrita)
  ├ PromptIcono (Image 30×30, teñida por familia)
  └ PromptNombre (TextBlock 16)
```

**La tecla sale de `OpensPanel`, no de la clase del objetivo.** Es la misma
interfaz que ya usaba el personaje para decidir si la E abre algo, así que un
dron con almacén o una terminal nueva entran por aquí sin tocar nada.

**El icono sale del ítem y se tiñe con el color de su familia**, los mismos
cinco del borde de la casilla pero en versión clara: sobre un panel oscuro, el
azul 0,16/0,30/0,46 de la casilla no se vería. Un cofre o un banco no tienen
ítem y entonces no hay icono que poner, y la fila se encoge sola.

El `PromptText` viejo se queda en el árbol, **colapsado**: reparentar widgets
arriesga las referencias del grafo por una limpieza que no se ve.

**El aviso se apaga mientras haya un panel abierto.** Se montaba encima de la
línea de ayuda del cofre, y mirar un cofre que ya tienes abierto no necesita que
te digan cómo se abre. Al cerrar hace falta `RepintarAviso`, que vuelve a
preguntar al interactor: `MostrarAviso` solo suena cuando **cambia** el
objetivo, y cerrar un panel no cambia ninguno, así que sin eso el aviso se
quedaba apagado hasta mirar a otra cosa y volver.

### Las cabeceras de la mochila y del cofre

Las dos decían lo mismo en una sola línea larga que mezclaba estado y controles.
Ahora el estado va arriba y los controles en su propia línea debajo de la
rejilla, y los dos paneles dicen lo mismo en el mismo orden:

| | Antes | Ahora |
|---|---|---|
| Mochila | `MOCHILA  Casillas: 8/40  Peso: 31,2 kg  [E] cerrar` | `MOCHILA   8/40 casillas   31,2 kg` + línea de ayuda |
| Cofre | `Caja de suministros  Peso: 9,5 kg  clic marca · F pasa...` | `Caja de suministros   5/16 casillas   9,5 kg` + línea de ayuda |

El cofre no sabía cuántas casillas tenía ocupadas: `UInventoryComponent` no
expone un recuento, así que se cuenta en el bucle que ya recorría sus casillas,
igual que la mochila con `Usadas`.

### El aviso subió de 0,62 a 0,56 de alto, y el motivo es de medición

A 0,62 el aviso cae justo donde la ventana del editor tiene encima el navegador
de contenido: no salía en **ninguna** captura, y no había forma de juzgarlo. Es
la misma trampa que escondió el bloque del arma. A 0,56 sigue por debajo de la
mira y muy por encima de la barra rápida, y además se puede comprobar.

### La guardia del enemigo: era un cast impuro, no el nodo de la rama

Llevaba dos tandas anotado que «el cast a `EnemyBase` no prende desde el DSL».
La causa real era otra y es más simple:

```
(bind _equip (cast EquipComponent (GetComponentByClass ...)))   ; IMPURO
(if (IsValid _equip) ... (else ...rama del enemigo...))
```

**Un cast impuro tiene pin de fallo, y si nadie lo conecta la cadena de
ejecución muere ahí.** `ABP_Astronaut` lo comparten el jugador y el enemigo, y
el enemigo **no lleva `UEquipComponent`**: el cast fallaba y todo lo que venía
después dejaba de ejecutarse. No es que la rama estuviera mal escrita; es que
nunca se llegaba a ella.

Lo delató medir las dos cosas a la vez:

| Medido en PIE | Antes | Ahora |
|---|---|---|
| `IsWeaponReady` del actor | **true** | true |
| `bWeaponReady` del AnimBP | **false** | **true** |
| ¿El AnimBP se actualizaba? | **sí** — `Speed` seguía a la velocidad real, 160 contra 160 | sí |

Que `Speed` siguiera a la velocidad real mientras `bWeaponReady` no se movía es
lo que descartó «el AnimBP no corre» y dejó solo la explicación de la cadena
cortada. Los tres casts de `BlueprintUpdateAnimation` van ahora **puros**.

La pregunta en sí va por `ICombatPoseInterface` con `(message ...)`, que es lo
que el DSL sí sabe llamar; quien no la implemente devuelve `false`.

**`PonerArmaLista` sigue ahí, vacía.** El DSL se niega a borrarla
(«an animation node can bind a property to a function»). Hay que quitarla a mano
en el editor.

### Comprobado en PIE

| Caso | Resultado |
|---|---|
| Recoger 11 montones con `RecogerDelSuelo` | mochila **8/40**, **31,2 kg** |
| Aviso mirando un montón | marco, tecla **F**, icono de Helio-3 en azul, «Recoger Helio-3 x8» |
| Aviso mirando un cofre | tecla **E**, sin icono, «Abrir Caja de suministros» |
| Cabecera del cofre | «Caja de repuestos  **2/24 casillas**  7,8 kg» |
| Cabecera de la mochila | «MOCHILA  **8/40 casillas**  31,2 kg» |
| El aviso con el cofre abierto | **apagado**, ya no pisa la línea de ayuda |
| Enemigo en alerta | `IsWeaponReady` **true** y `bWeaponReady` **true**, brazo en guardia |
| Los tres assets tras guardar | `BS_UP_TO_DATE`, sin paquetes sucios |

### Lo que esta tanda deja abierto

### La papelera avisa en rojo

El resalte de destino era el mismo cian para todos, y soltar en TIRAR no es
mover de casilla: saca el objeto al suelo. Ahora `PintarBorde` mira
`EsDescarte` dentro de la rama del arrastre y pinta **0,95 / 0,27 / 0,22**,
que es el mismo rojo de su color en reposo subido de tono, así que la casilla
no cambia de identidad al iluminarse.

### Por qué el ratón real sigue sin probarse

No es que falle: **la sesión es remota**. El clic en segundo plano se rechaza
con «the user is pressing keys» de forma sostenida, y la captura de pantalla
completa devuelve **0×0**, que es lo que pasa cuando no hay escritorio local
que tomar. Con Escritorio remoto o la consola bloqueada no hay forma de
inyectar ratón: hay que probarlo sentado delante de la máquina.

Lo que sí está comprobado sin ratón: el `UserWidget` de la casilla sigue
siendo `Visible` —la trampa clásica que mata los eventos de ratón—, los
cinco manejadores (`OnMouseEnter`, `OnMouseLeave`, `OnDragEnter`,
`OnDragLeave`, `OnDrop`) existen y compilan, y `PintarBorde` es el único
sitio que toca el color.

### Lo que esta tanda deja abierto

- **El hover, el resalte de destino y el rojo de la papelera no se han visto
  con ratón de verdad**, por lo de arriba. Es lo primero que hay que mirar al
  jugar sentado delante.
- **`PromptText` sigue en el árbol, colapsado y sin usar.**
- **`SetAwareness(TRANQUILO)` no baja la guardia si el jugador sigue delante**:
  el temporizador de sospecha a 12 Hz vuelve a subirla al instante. Es correcto,
  pero conviene saberlo al medir.
- ~~No hay panel de detalle del ítem.~~ **Resuelto**: ver «La ficha del ítem».

## Bloque 4 — Guardar y cargar la partida

Era el hueco más grande que quedaba: se podía jugar una hora y al cerrar el
editor no quedaba nada. Ahora hay guardado completo del estado del sandbox.

| Asset / clase | Qué es |
|---|---|
| `Core/SpaceMountSaveGame.h` | `USpaceMountSaveGame : USaveGame`, el contenedor |
| `Core/SaveGameSubsystem.h` | `USaveGameSubsystem : UGameInstanceSubsystem`, quien guarda y carga |
| `Input/Actions/IA_QuickSave` | **F5** |
| `Input/Actions/IA_QuickLoad` | **F9** |
| `WBP_CharacterHUD.AvisoGuardado` | «PARTIDA GUARDADA» / «PARTIDA CARGADA», 1,8 s |

Qué se guarda: mapa, posición y rotación del jugador, vida, las 40 casillas de
la mochila, la ranura empuñada, el contenido de **todos** los cofres del mapa,
**todos** los pickups del suelo con su transformada, y las recetas
desbloqueadas.

**Lo que se guarda es `ItemID`, no el puntero al data asset.** Es la regla 4 del
proyecto, y aquí es lo que hace que un guardado siga valiendo si mañana el
catálogo se mueve de carpeta. Al cargar, `UItemRegistry` traduce de vuelta.

**La rotación que se guarda es la del controlador, no la del actor.** Con cámara
en tercera persona el cuerpo mira hacia donde anda; restaurar el yaw del actor
devolvería al jugador mirando a cualquier parte menos a donde estaba mirando.

**El nombre del mapa sale de `GetCurrentLevelName(Mundo, true)`**, que quita el
prefijo de PIE. Sin eso, un guardado hecho en el editor guardaría
`UEDPIE_0_L_TestSandbox` y al cargarlo buscaría un nivel que no existe.

**Cargar en otro mapa no se puede hacer de golpe.** El estado se guarda en
`Pendiente`, se llama a `OpenLevel` y un temporizador de **0,2 s** lo aplica una
vez el mundo nuevo existe. Aplicarlo antes sería escribir sobre actores que
están a punto de ser destruidos.

**Los pickups del suelo se destruyen todos y se vuelven a generar**, con
`AlwaysSpawn`: si se intentara casar los que hay con los guardados habría que
identificarlos, y un pickup no tiene identidad — es su ítem, su cantidad y dónde
está.

### Tres funciones nuevas en los componentes, y por qué no se tocó nada más

El guardado no escribe en la vida ni en el inventario por la puerta de delante:
eso dispararía los delegados de daño y de muerte al cargar.

| Función | Por qué existe |
|---|---|
| `UInventoryComponent::RestoreSlots` | escribe las casillas de golpe y emite `OnInventoryUpdated` una vez, no cuarenta |
| `UHealthComponent::RestoreHealth` | escribe `CurrentHealth` y `bIsDead` **sin** pasar por `SetHealth`, que emitiría `BP_OnDamaged` y la muerte |
| `UCraftingComponent::RestoreUnlockedRecipes` | aditiva, y solo añade recetas que existan de verdad en la tabla |

### El subsistema necesitó un accesor estático

`SubsystemBlueprintLibrary.GetGameInstanceSubsystem` **no se puede colocar desde
el DSL** (`[node-create-failed] … this kind of node is not allowed there`): está
marcado `BlueprintInternalUseOnly`. La salida es la misma que ya usaba
`UItemRegistry`: un `static BlueprintPure` propio, `USaveGameSubsystem::Obtener`,
con `meta=(WorldContext="Contexto")`.

### Comprobado en PIE, rompiendo el estado a propósito

No vale guardar y cargar seguido: si no se rompe nada por medio, cargar no
demuestra nada.

| Momento | Casillas | Peso | Vida | Posición | Pickups |
|---|---|---|---|---|---|
| Antes de guardar | 8 | 31,2 kg | 61 | (70, 0) | 3 |
| **Roto a mano** | 2 | 5,6 kg | 12 | (2570, 1800) | 9 |
| Después de cargar | **8** | **31,2 kg** | **61** | **(70, 0)** | **3** |

La ranura empuñada vuelve a la 4, que es la que se guardó.

El cofre, en una segunda pasada y vaciándolo de verdad (no con
`DropSlotToWorld`, que no lo toca si al cofre le falta `DropPickupClass`):

| Momento | Caja de enfermería |
|---|---|
| Antes | Chatarra 6, Helio-3 7, Placa 3, Célula 2 |
| Vaciada a la mochila | **nada** |
| Después de cargar | **Chatarra 6, Helio-3 7, Placa 3, Célula 2** |

Y leyendo el fichero guardado con `LeerPartida`: mapa `L_TestSandbox`, vida 61,
7 líneas de mochila, **3 cofres**, 3 pickups de suelo y **7 recetas**, con
`BalizaRescate` entre ellas — la que nace bloqueada y se había desbloqueado a
mano.

### Lo que el guardado deja abierto

- **Hay una sola ranura**, `SpaceMount_01`. `GuardarPartida` acepta el nombre,
  pero nadie ofrece elegir.
- ~~El menú principal no tiene CONTINUAR, ni el de pausa GUARDAR y CARGAR.~~
  **Resuelto**: ver «Los botones: CONTINUAR en el menú y GUARDAR/CARGAR en la pausa».
- **No se guarda el estado de los enemigos**: vuelven vivos y en su sitio de
  origen. Para el sandbox da igual; para una misión no.
- **Ni F5 ni F9 se han pulsado de verdad.** Las dos teclas están en
  `IMC_Default.DefaultKeyMappings` y los dos eventos del personaje están
  cableados y compilados, pero el guardado se ejerció llamando al subsistema.

## La ficha del ítem

El nombre estaba solo en el tooltip, así que el peso, la descripción y lo que
hace un objeto no se veían en ninguna parte del juego.

`DetalleCaja` cuelga de `PanelContenido`, debajo de la rejilla y de la línea de
ayuda, con el mismo marco de 9 cortes que el resto. Cuatro líneas:

| Línea | Qué pone |
|---|---|
| `DetalleNombre` | el nombre, 14 negrita |
| `DetalleMeta` | `Consumible · 1,8 kg/ud · x2 · pila de 40` |
| `DetalleDesc` | la descripción del catálogo, con ajuste a 470 px |
| `DetalleEfecto` | `Al usarlo (R): recupera el 100% de la vida maxima` |

**La línea de efecto se oculta si el objeto no hace nada.** Un recurso no tiene
por qué dejar un hueco vacío bajo su descripción: solo sale con `HealFraction`
por encima de cero, o con `bUnique` («Solo cabe uno en la mochila»).

**No hace falta suscribirse a nada.** `SetMarkedSlot` ya emite
`OnInventoryUpdated`, así que marcar una casilla repinta el inventario entero y
la ficha se rellena dentro de ese mismo recorrido, comparando el índice con
`GetMarkedSlot`. Desmarcar la apaga sola, porque cada refresco empieza llamando
a `MostrarDetalle` con `null`.

**La comprobación va antes del salto de la barra rápida**, para que una ranura
marcada de la barra también enseñe su ficha. Y lo marcado en el cofre manda
sobre lo de la mochila, porque `RefrescarCofre` corre después.

### Y no se veía por dónde se miraba, otra vez

El panel de la mochila va centrado, así que añadirle la ficha lo hace más alto
por abajo — y el tercio inferior del visor de PIE **queda detrás del navegador
de contenido** en la ventana del editor. La ficha salía en la captura justo un
par de píxeles por debajo del corte.

Es la misma trampa que escondió el bloque del arma. Se comprobó subiendo el
ancla del panel a 0,30 para una captura y devolviéndola a 0,50 después: la ficha
sale entera, con las cuatro líneas. **En una partida a 1080p el panel cabe de
sobra**; lo que no cabe es en el visor acoplado del editor.

## La limpieza: lo que se fue y lo que no

| Qué | Resultado |
|---|---|
| `BPDA_ItemBase`, `E_ItemType`, `S_InventorySlot`, `BPI_Interactable` | **borrados**: eran espejos en Blueprint de clases C++ y formaban un ciclo cerrado sin un solo referenciador externo |
| Los seis `.exr` del skybox | movidos a `Art/Source/Skybox/`, fuera de `Content/` |
| `T_Matteo_Retrato`, la carpeta `guns` | ya no existían |
| Texturas por encima de 2048 sin capar | **cero**: el pase del blaster ya las dejó todas |

**`delete_asset` devuelve `true` y no borra el fichero.** Las cuatro siguieron
en disco después de que Python dijera que sí. Se borraron con `git rm` con el
editor cerrado, que es lo único que se puede comprobar.

### Las ocho «copias» de `8k_earth_clouds` NO son la misma copia

Este documento llevaba tandas diciendo que era «la misma textura ocho veces» y
que borrar siete ahorraría unos 100 MB. Medido con `md5sum`: **los ocho ficheros
tienen hash distinto**. Son ocho importaciones de la misma imagen, cada una con
su GUID de paquete. La imagen se repite; los ficheros no.

Eso cambia el cálculo y por eso **no se han borrado**:

- La carpeta `Contenido planetas pruebas` **el motor no la lee**: un
  `scan_paths_synchronous(force_rescan=True)` sobre ella devuelve cero assets,
  así que no hay forma de comprobar quién referencia a cada copia antes de
  quitarla.
- Borrarlas **no encoge el repositorio**: `.git` pesa 1,8 GB y los objetos de
  LFS siguen ahí aunque el fichero desaparezca del árbol de trabajo.
- El usuario las dejó «por si sirven en el futuro».

Lo que sí es cierto y sigue pendiente: son **123 MB** en
`texturas_planet/`, 89 de ellos en esos ocho ficheros. Reducirlo de verdad pide
reimportar lo que se vaya a usar y reescribir la historia de LFS, que es una
tanda aparte y una decisión del dueño del repositorio, no una limpieza.

## Los botones: CONTINUAR en el menú y GUARDAR/CARGAR en la pausa

El bloque 4 dejó el guardado funcionando pero solo alcanzable con F5 y F9.
Ahora está donde lo busca cualquiera.

| Menú | Botones nuevos |
|---|---|
| `WBP_MainMenu` | **CONTINUAR**, el primero de la botonera |
| `WBP_PauseMenu` | **GUARDAR** y **CARGAR**, justo tras REANUDAR, más `AvisoPausa` |

**Un botón que no sirve no se pinta.** `CONTINUAR` y `CARGAR` salen `Collapsed`
si `HayPartida` es falso, no deshabilitados. En una partida recién empezada un
botón apagado es ruido; y el `Construct` es el sitio correcto para decidirlo
porque los dos menús se crean cada vez que se abren.

**El aviso de la pausa no reutiliza el del HUD, y tiene que ser así.**
`AvisoGuardado` se borra con un `Delay` de 1,8 s, y **con el juego pausado un
`Delay` no corre**: el cartel se quedaría puesto para siempre. `AvisoPausa` se
escribe al pulsar y se va solo cuando el menú se cierra, que es lo que dura.

**CARGAR despausa antes de cargar.** Si el guardado es de otro mapa, aplicarlo
va por un temporizador de 0,2 s tras `OpenLevel`, y un temporizador no corre con
el juego pausado: el mapa se abriría y el estado no se aplicaría nunca.

### Comprobado en PIE

El camino de CONTINUAR se ejerció entero desde `L_MainMenu`, que es justo el
caso que F5 y F9 nunca tocan: cargar **desde otro mapa**.

| Caso | Resultado |
|---|---|
| Menú principal con partida | **CONTINUAR** arriba, con el marco del proyecto |
| Menú principal sin partida | **no está**; JUGAR, OPCIONES y SALIR sin moverse |
| Pausa con partida | PAUSA / REANUDAR / **GUARDAR** / **CARGAR** / … |
| Cargar desde `L_MainMenu` | abre `L_TestSandbox` y deja **4 casillas, 16,9 kg, vida 94, (250, 110)** |
| Lo que decía el fichero | mapa `L_TestSandbox`, vida 94, 4 líneas de mochila |

### Tres rarezas de Python que costaron una ronda cada una

- **La propiedad de estilo de un `Button` es `widget_style`**, no `style`. Con
  `style` salta una excepción que aborta el script a medias: el botón queda
  creado y sin estilo.
- **`is_variable` no se puede escribir**, y `bIsVariable` tampoco se puede leer
  («is protected»). Se toca con
  `toggle_widget_as_variable(widget_blueprint=, widget=, is_variable=)`, con los
  **tres** argumentos.
- **Un `Button` creado por script nace como variable; un `TextBlock` no.** Por
  eso el DSL aceptaba `self.BtnCargar` y rechazaba `self.AvisoPausa` con
  «names no function».

### Cómo se abrió el menú de pausa sin tocar el teclado

Los eventos de Enhanced Input existen en la clase generada como funciones con
nombre largo: el de Escape es
`inp_act_evt_ia_pause_k2_node_enhanced_input_action_event_2`, y acepta
`(InputActionValue(), 0.0, 0.0, IA_Pause)`. Llamarla abre el menú de verdad,
pausa incluida. Es la vía más cercana al teclado que se puede alcanzar desde
Python, ya que el `LocalPlayer` no está expuesto.

### Lo que esto deja abierto

- **Ningún botón se ha pulsado con el ratón**: la sesión es remota y no hay
  escritorio local donde inyectar clics. Los grafos están releídos del asset y
  el camino de CONTINUAR se ejerció llamando al subsistema.
- **La pausa sin partida no se capturó aparte.** Es la misma comprobación
  `HayPartida` que el menú principal, que sí se vio en los dos estados.
- **Sigue habiendo una sola ranura.** Los botones no ofrecen elegir.

## Bloque 5 — Arsenal, props de los objetos y números de daño

### El arma dejó de ser una: hay cuatro

Hasta aquí el único arma jugable era el blaster. Ahora hay cuatro, y ninguna es
una copia con otro número: cada una responde distinto al disparar.

| Arma | Daño | Cadencia | Perdigones | Disparos | Cono | Peso |
|---|---|---|---|---|---|---|
| Pottercrull (blaster) | 25 | 0,25 s | 1 | 10 | 0° | 2,0 kg |
| Carabina Krahe | **48** | 0,62 s | 1 | **6** | 0° | 4,2 kg |
| Avispa MK-II | **11** | **0,09 s** | 1 | **26** | 1,1° | 2,6 kg |
| Disgregador de plasma | 16 | 0,85 s | **4** | **4** | 4° | 5,5 kg |

**El daño del disgregador es POR PERDIGÓN, no por disparo.** Cuatro por tiro, así
que a bocajarro pone 64 y a diez metros casi nada. `PelletsPerShot` está acotado
a `MaxPerdigones` = 6 porque cada perdigón tiene su propio cilindro de rayo y los
seis se crean en el constructor: un array que crece en ejecución obligaría a
generar componentes en caliente.

**El cono se midió disparando, no se eligió.** Empezó en 7°, que a 7 m son 86 cm
de radio: de cuatro perdigones entraba **uno**. A 4° entran tres:

| Cono | Perdigones que aciertan a 7 m | Daño |
|---|---|---|
| 7° | 1 de 4 | 40 (y por un crítico) |
| **4°** | **3 de 4** | 8 + 12 + 8 = **28** |

Que los tres números sean distintos es la prueba de que la zona se aplica
**por perdigón**: 8 = 16 × 0,5 (mano o pie), 12 = 16 × 0,75 (pierna).

**La puntería del jugador sigue en cono 0** salvo el disgregador y la Avispa. Su
mira está en el centro de la pantalla y un láser que no va exactamente ahí se
siente roto; la dispersión es para las armas que la justifican.

### La sensación de disparo: retroceso, sacudida y encuadre

Tres cosas nuevas en `AWeaponBase`, todas por arma:

- **`RecoilPitch` / `RecoilYaw`** llaman a `AddPitchInput` / `AddYawInput` del
  `PlayerController`. El pitch va siempre hacia arriba con una variación de
  ±25 %; el yaw es simétrico, para que el arma no se desvíe siempre al mismo
  lado. Un enemigo sin controlador de jugador no retrocede, y es correcto.
- **`CameraKick`** llama a `UAimCameraComponent::Golpe`, que echa la cámara
  atrás y arriba y le mete roll. La fuerza **decae al cuadrado**
  (`Amp × Resto²`), que es lo que hace que el golpe se note seco y no como un
  empujón largo.
- **`AimFovOverride` / `AimArmOverride`**: cada arma tiene su encuadre de
  guardia. Los aplica `UEquipComponent::AplicarEncuadreDeArma`, llamado desde
  `Draw` y desde `Holster`; 0 significa «el del personaje».

Medido en PIE apuntando con cada una:

| Arma | Brazo de cámara | FOV |
|---|---|---|
| Sin arma | 400 | 90 |
| Pottercrull | 230 | 68 |
| Disgregador | 300 | 80 |
| Avispa | 260 | 74 |
| **Carabina** | **170** | **50** |

La carabina cierra a 50° de FOV, que es lo que la hace sentirse de precisión sin
tener mira telescópica de verdad.

**El golpe de cámara enciende el Tick y lo apaga solo.** `AplicarGolpe` devuelve
si sigue vivo, y la condición de apagado pasó a `bLlegado && !bSacudiendo`: sin
eso, un disparo durante la mezcla de zoom dejaba el tick encendido para siempre.

### El rayo ya no es un cilindro gris

`M_Laser_Beam` es aditivo, sin iluminar y a dos caras, con parámetro de color.
`AWeaponBase::BeginPlay` crea un `UMaterialInstanceDynamic` y le escribe
`Color` con el `BeamColor` del arma, así que **el color del rayo sale de un
sitio solo**: antes el color estaba en la luz y el cilindro iba con el material
por defecto.

`bDrawDebugTrace` pasa a **false en las cinco armas**: ya hay un haz de verdad,
y la línea de depuración encima se veía como un segundo disparo.

### Los números de daño

`ADamageNumberActor` es un actor con `UTextRenderComponent` que sube, se desvía
a un lado y se desvanece. Lo genera `AWeaponBase::Perdigon` **después** de
aplicar el daño, para que `IsDead()` ya recoja el disparo que mata.

| Caso | Color |
|---|---|
| Impacto normal | blanco |
| Zona crítica (multiplicador ≥ 1,5) | ámbar |
| El disparo que mata | rojo |

**No es UMG, y no por gusto.** Desde C++ no se puede rellenar un `TextBlock` de
un widget cualquiera sin una clase base propia; un `TextRender` en el mundo se
coloca donde entró el láser, que es justo donde hay que mirar.

**Usa `DefaultTextMaterialTranslucent`, no el material de texto por defecto.**
El de serie es *masked*: ignora el alfa, así que el número no se desvanecía,
desaparecía de golpe.

**Cada perdigón lleva su número y su desvío lateral al azar.** Sin el desvío,
cuatro perdigones ponen cuatro números en el mismo píxel y se lee uno solo.

Medido en PIE:

| Caso | Resultado |
|---|---|
| Carabina al torso | **48**, enemigo 60 → 12 |
| El siguiente | **48**, 12 → 0, número en **rojo** |
| Disgregador, un tiro | **8 / 12 / 8**, vida 60 → 32 |
| Tamaño en pantalla a 7,6 m | se lee; subido de 26 a **36** tras verlo |

### Los objetos ya no son cubos

Los 23 ítems tenían `WorldMesh` vacío: los montones del mapa eran **cubos con
material**. Ahora hay **12 props** en `Art/Export/Props/`, generados por
`Art/Scripts/props_arsenal.py`, repartidos por familia:

| Prop | Ítems que lo usan |
|---|---|
| Lingote | Aleación de titanio, Fibra de carbono |
| Bidón | Cartucho de oxígeno, Helio-3 |
| Caja | Chatarra, Ración de campo |
| Maletín | Botiquín BRP, Kit de parches |
| Herramienta | Cortador de plasma, Escáner, Multiherramienta |
| Cristal | Cristal de silicio, Fragmento alienígena |
| Roca | Hielo de agua, Regolito lunar |
| Artefacto | Llave Krahe, Moscovio-115 |
| Placa | Núcleo de datos, Placa de circuito |
| Vial | Estimulante BRP |
| Celda | Célula de energía |
| Baliza | Baliza de rescate |

**La escala no se escribió a ojo: se deriva.** `WorldScale` vale
`(1/0,6) × max(1, 25/lado_mayor)`. El `1/0,6` deshace la escala 0,6 a la que se
colocan los pickups, para que el objeto se vea a su tamaño real; el segundo
factor agranda lo que mida menos de 25 cm, porque un vial de 6 cm en el suelo
lunar no se ve. Por eso el vial sale a 2,74 y el lingote a 1,67.

**Las armas nuevas NO llevan `WorldMaterial`, a propósito.** `ApplyItemVisuals`
sobrescribe **todas** las ranuras de material cuando ese campo está relleno, y
estas mallas traen dos (cuerpo y acento). Dejarlo vacío es lo que conserva el
acento de color.

**Y hacía falta `OnConstruction`, no solo `BeginPlay`.** `ApplyItemVisuals`
corría en `BeginPlay`, que en el editor no corre nunca: los montones colocados
en el mapa seguían viéndose como cubos y solo se convertían en su prop al dar a
Play. Es el mismo despiste de siempre — comprobar en el sitio donde se mira.

### El medidor de calor ya es el arma que llevas

`T_UI_BlasterSilueta` estaba **escrita dentro del material**, así que con la
carabina en la mano la esquina seguía enseñando una pistola.

- `AWeaponBase::HudSilhouette` (soft ref) y `GetHudSilhouette()`, que carga
  **síncrono**: el medidor se repinta en el fotograma en que desenfundas.
- `M_UI_ArmaCalor` es el material nuevo, con la silueta como **parámetro de
  textura** además del `Calor` que ya había.
- `AlDesenfundar` pide el arma al `UEquipComponent` y escribe el parámetro en
  el material dinámico que el widget ya usaba para el calor.

Las tres siluetas salen de `Art/Scripts/siluetas_armas.py`: render ortográfico
de la malla de verdad, emisión blanca sobre transparente, mirando por el eje
más fino y con el cañón horizontal — el mismo método que la del blaster.

**`M_UI_WeaponHeat` no se pudo modificar, hubo que rehacerlo.** En UE 5.9
`Material.expression_collection` **no está expuesto a Python**, así que a un
material existente no se le pueden añadir ni releer nodos. Lo que sí se puede es
crear uno nuevo con `MaterialEditingLibrary` y reapuntar el pincel del widget.
`M_UI_WeaponHeat` queda sin usar.

Visto en partida, no deducido: «Carabina Krahe **3 / 6**» con la silueta del
fusil y «Disgregador de plasma **2 / 4**» con la del cañón acampanado.

### El cielo: un cubemap sobre una esfera, no seis planos

«Se ve cuadrado y con mala resolución» era exacto, y las dos cosas tenían causa
distinta.

**Lo cuadrado eran seis planos.** El cielo estaba montado como seis mallas con
una textura por cara: seis juntas que ningún solape esconde del todo. Lo que
hace Unreal —y lo que dice la documentación de Epic y los hilos de su foro— es
muestrear un **cubemap por dirección**, con `TextureSampleParameterCube`
alimentado por `CameraVector`, en un material **sin iluminar y a dos caras**
sobre una **esfera**. Muestrear por dirección no tiene juntas porque no hay seis
mallas.

**Unreal no importa seis ficheros sueltos como cubemap.** Lee un panorama
long-lat en `.hdr` o `.dds` y lo convierte él. De ahí
`Art/Scripts/skybox_equirect.py`, que pasa las seis caras a un equirectangular
de **4096×2048** con muestreo bilineal.

| Antes | Ahora |
|---|---|
| 6 actores `SKY_*` con un plano cada uno | **1** actor `SKY_Cupula` con `SM_SkySphere` |
| Textura por cara, `TA_CLAMP`, 1 % de solape | `T_SkyGalaxy_Cube`, un `TextureCube` |
| Costuras en las 12 aristas | ninguna: no hay aristas |

**Lo borroso son 512 píxeles por cara, y eso no lo arregla ningún import.** Una
cara cubre 90°: para verse nítida a pantalla completa harían falta unos 1.920 px.
Subir `MaxTextureSize` no inventa detalle. Lo que sí lo aporta es añadirlo
aparte: el script siembra **28.840 estrellas** directamente en el panorama, en
coordenadas esféricas.

- **Repartidas de verdad por la esfera**: `theta = acos(1 − 2v)`. Sorteando
  theta directamente se amontonan en los polos.
- Brillo por ley de potencia y cuatro tonos (azulada, blanca, amarilla, rojiza).
- **En el panorama y no como textura repetida en el material**: repetida se ve
  el mosaico, y además una estrella puede cruzar donde antes había junta.

La luz de cielo lee **el mismo cubemap** (`SLS_SPECIFIED_CUBEMAP`), así que el
relleno de la escena tiene el color del cielo que se ve.

### Lo que este bloque deja abierto

- **El agarre de las tres armas nuevas está estimado, no medido.** Se modelaron
  en el marco del blaster, así que comparten su rotación de agarre exacta, pero
  la traslación es `(−3, 0, 0)` a ojo. Falta la medición contra el hueso
  `hand_r` que sí tiene el blaster.
- **Ninguna de las tres se ha disparado con ratón de verdad.** La sesión es
  remota: el clic en segundo plano se rechaza y la captura de pantalla completa
  devuelve 0×0. Todo se ejerció por `FireEquipped` y `RecogerDelSuelo`, que son
  el camino real del input pero no el input.
- **La Avispa no se probó disparando**, solo recogiéndola y desenfundándola.
  Con 26 disparos a 0,09 s, su ráfaga completa es lo que falta por ver.
- **El relleno apagado del medidor se lee más claro de lo pensado.** El verde
  apagado es (0,05 / 0,22 / 0,09) y en pantalla contrasta poco con el relleno.
- **Las tres armas nuevas no salen de ningún cofre ni enemigo**: están como
  pickups delante del punto de aparición. Para una misión tendrán que entrar en
  alguna `LootTable`.
- **El terreno sigue blanco quemado.** La luz direccional está a 7,0 sobre un
  material claro; no es del cielo nuevo.

## Cada arma se sostiene distinto: cuatro guardias, no una

El bloque 5 dejó cuatro armas compartiendo **una sola pose de guardia**, la del
blaster. Un fusil de 75 cm sostenido como una pistola deja la culata flotando y
la mano izquierda sin tocar el guardamanos.

### El agarre ya estaba bien: se midió antes de tocarlo

Lo primero fue comprobar si la traslación estimada `(−3, 0, 0)` de las tres
armas nuevas era mala. No lo era. Medido en PIE en espacio del hueso `hand_r`,
donde **+X es hacia abajo (la culata), −Y el cañón y Z la anchura**:

| Arma | Culata bajo la muñeca | Cañón fuera del frente |
|---|---|---|
| Pottercrull | **+9,4 cm** | 0,8° |
| Carabina Krahe | **+10,1 cm** | 2,9° |
| Avispa MK-II | **+8,8 cm** | 0,7° |
| Disgregador | **+10,7 cm** | 3,5° |

Las tres caen en la misma banda que el blaster, cuyos 9,37 cm están medidos y
documentados. **El agarre no era el problema; la pose sí.**

### Tres poses nuevas, resueltas como las anteriores

`A_Astronaut_AimRifle`, `_AimSMG` y `_AimHeavy` (24 fotogramas) se generan en
`Art/Scripts/poses_guardia.py` con el mismo método que el desenfunde: se fijan
**posiciones de muñeca**, no ángulos, y un descenso por coordenadas busca los
ángulos de clavícula, hombro y codo que las alcanzan.

| Pose | Error de muñeca der / izq | Manos separadas | Cañón fuera del frente |
|---|---|---|---|
| `A_AimRifle` | 0,45 / 0,33 mm | **17,0 cm** | **0,0°** |
| `A_AimSMG` | 0,36 / 0,41 mm | **19,2 cm** | **0,0°** |
| `A_AimHeavy` | 0,24 / 0,37 mm | **23,4 cm** | **0,0°** |

Tres cosas que se heredan del trabajo anterior y conviene no volver a deducir:

- **La mano izquierda se resuelve en espacio de `hand_r`, fotograma a
  fotograma.** Por eso la separación entre manos es **idéntica en los cinco
  fotogramas medidos** de cada pose: las dos manos no pueden separarse pase lo
  que pase con la respiración.
- **La matriz de `hand_r` se clava a mano** (X = (0,0,−1), Y = (0,−1,0),
  Z = (−1,0,0)), que es lo que deja el cañón a 0,0° del frente. El solver sólo
  persigue *dónde* cae la muñeca; su orientación quedaría en lo que saliera.
- **La respiración es un seno sobre 24 fotogramas**, así que cierra por
  construcción. Mueve la muñeca entre 12,5 y 24,9 mm según la pose.

**Recortar lo inalcanzable no basta: hay que fijar la extensión.** La primera
tanda dejó los tres apoyos izquierdos al **95 %** del brazo, que es un brazo
tieso, porque el recorte sólo actúa cuando el objetivo se pasa. Ahora `acercar`
coloca el objetivo a una extensión **dada** conservando su dirección: la
dirección lleva la intención (dónde cae la mano sobre el arma) y la distancia
la pone la anatomía. Quedan en 0,86 / 0,80 / 0,84.

### Quién elige la pose

| Pieza | Qué hace |
|---|---|
| `EWeaponGrip` | enum en `WeaponBase.h`: Pistola, Fusil, Subfusil, Pesada |
| `AWeaponBase::GripPose` | `EditDefaultsOnly`; cada Blueprint de arma dice de qué familia es |
| `UEquipComponent::GetGripPoseIndex()` | devuelve el entero, **0 sin arma** |
| `ABP_Astronaut.PoseArma` | entero escrito en `BlueprintUpdateAnimation` |
| `BlendListByInt` en el `AnimGraph` | cuatro `SequencePlayer`, mezcla de 0,2 s |

**Es un enum y no el nombre de una animación**: el arma dice qué clase de arma
es y el AnimBP decide qué clip le toca. Y el índice sale del **componente**, no
de un cast al arma, para que el AnimBP no tenga que conocer `AWeaponBase`.

**`BlendListByInt` y no cuatro estados.** Con estados, cambiar de arma es un
salto de clip; aquí las poses se mezclan. Un índice fuera de rango deja al
personaje en pose de reposo **sin avisar**, que es por lo que el enemigo —que
no lleva `UEquipComponent`— se fija explícitamente en 0.

### Comprobado en PIE

La prueba que vale es la separación entre manos: si el clip no hubiera
cambiado, sería la misma en las cuatro. Coincide **al decímetro de milímetro**
con lo medido en Blender:

| Arma | `PoseArma` | Manos en PIE | En Blender | Brazo de cámara | FOV |
|---|---|---|---|---|---|
| Pottercrull | **0** | 14,1 cm | 14,12 | 230 | 68 |
| Carabina Krahe | **1** | **17,0 cm** | 17,0 | **185** | **50** |
| Avispa MK-II | **2** | **19,3 cm** | 19,2 | 260 | 74 |
| Disgregador | **3** | **23,4 cm** | 23,4 | 300 | 80 |

La carabina subió de 170 a **185** de brazo: el `SpringArm` lo acorta además
por colisión —medido, 134 cm reales con el brazo pedido en 185—, y a 170 con
algo cerca la cámara se metía demasiado dentro del personaje.

### El `shot` de Unreal no sirvió para juzgar estas poses

Tres capturas seguidas salieron inservibles: una del visor del editor mirando
al cielo, otra de la zona de pickups sin el personaje en cuadro, y una tercera
con el personaje a seis metros. `set_level_viewport_camera_info` se escribe y
se relee correctamente, y aun así `shot` no captura desde ahí con PIE en marcha.

La revisión se hizo **en Blender**, con la cámara puesta por código y el arma
colocada en el hueso con la rotación de agarre medida
(`scratchpad/render_poses.py`). Es el mismo criterio que ya estaba escrito para
las muertes: **una pose se revisa desde donde se controla la cámara**, y en
Unreal los números; en Blender, la imagen.

### Lo que esto deja abierto

- **El cañón de la carabina y el disgregador cae 2,9° y 3,5°** respecto al
  frente, contra 0,8° del blaster. Es del modelo, no de la pose: su eje largo
  no está perfectamente alineado en el `.blend`.
- **La mano izquierda sigue abierta.** El rig tiene un nudillo por dedo, así
  que el apoyo no cierra sobre el guardamanos. Es la misma limitación que ya
  estaba anotada para la derecha.
- **`A_Draw` y `A_Holster` siguen siendo los de pistola.** Desenfundar una
  carabina hace el gesto del blaster y acaba mezclando a la guardia de fusil.
- **Nadie lo ha jugado con ratón y teclado.** La sesión es remota: el clic en
  segundo plano se rechaza y la captura de pantalla completa devuelve 0×0.

## El cofre de verdad, el aviso que saltaba de lejos y la cadencia

### El cofre ya no es un cubo

El modelo que dejó el usuario entra **directo, sin pasar por Blender**, y eso se
midió antes de decidirlo: base y tapa con UVs (`UVChannel_1`), un material,
15.648 tris, apoyado en Z = −0,08 cm y centrado en XY, 115×82×74 cm. No había
nada que corregir, así que pasarlo por Blender habría sido trabajo por gusto.

Los fuentes van a `Art/Source/Chest/`, fuera de `Content/`, que es la regla 1
del proyecto; llegaron en `Content/SpaceMount/assts/cofres/` y esa carpeta se
borró.

| Asset | Qué es |
|---|---|
| `Systems/Inventory/Chests/SM_Chest` | la malla, base y tapa unidas en una pieza |
| `Chests/M_Chest` | los cuatro canales cableados |
| `Chests/Textures/T_Chest_*` | BaseColor, Normal, Roughness, Metallic, tope 2048 |

**Roughness y Metallic volvieron a entrar como sRGB.** Es la tercera vez en este
proyecto —el astronauta, el blaster y ahora el cofre— y el patrón es siempre el
mismo: el import acierta con el Normal porque lo detecta **por el nombre del
fichero**, y cuela los demás como color. Corregidos a `SRGB=false` y `TC_Masks`.

El fuente trae además un `MetallicSmoothness` empaquetado a la manera de Unity
(metálico en R, suavizado en A). Se usa el `Rougness.tga.png` suelto, que no
necesita desempaquetar nada.

**Cambiar la malla en el Blueprint no llegó a los tres cofres del mapa.** Los
actores colocados llevan la malla **serializada en la instancia**, así que
seguían siendo cubos después de tocar la clase. Hay que escribirla actor por
actor y guardar el nivel.

| Cofre | Escala | Ancho real |
|---|---|---|
| Caja de repuestos (taller) | 0,95 | **109 cm** |
| Caja de suministros | 0,84 | 97 cm |
| Caja de enfermería | 0,62 | **71 cm** |

### El aviso de recoger saltaba a cuatro metros, y no era la esfera del Blueprint

Reportado como que detecta las armas de muy lejos. Lo primero fue mirar el
radio, que estaba en **180 cm** en la clase: más de lo que apetece, pero no
explicaba lo que se veía. Lo que lo explicaba es que **cada montón del mapa
tenía su propio radio guardado**, y ninguno era 180:

| Radio de mundo de los 15 pickups | Antes | Ahora |
|---|---|---|
| Valores distintos encontrados | 180 / 300 / 341 / 356 / 357 / **493** | **150** en los quince |
| Distancia a la que saltaba el aviso | 320 cm y más | **180 cm** centro a centro |

El 493 no es un despiste al colocarlos: **el radio se guarda sin escalar y la
esfera que cuenta es radio × escala del actor**. Los props nuevos del bloque 5
llevan `WorldScale` de hasta 2,74 —el vial, que si no no se ve en el suelo—, así
que el mismo número producía esferas del doble y del triple. Ahora se fija el
radio de **mundo** a 150 cm dividiendo por la escala de cada uno.

Los 180 cm de la medida final son de centro a centro: con la cápsula del
personaje de por medio, es estar justo encima del objeto.

**Cabo suelto honesto:** lo que se genere al tirar un objeto nace con los 150 cm
**sin escalar** del Blueprint, así que un prop grande volverá a tener la esfera
de más. El arreglo bueno es normalizar el radio por la escala en
`APickupActorBase`, donde ya se aplica el aspecto; queda pendiente.

### La cadencia ya dice de qué arma se trata

Estaban demasiado juntas y la carabina era la peor: 48 de daño cada 0,62 s se
siente automática, no de precisión.

| Arma | Antes | Ahora | Daño |
|---|---|---|---|
| Avispa MK-II | 0,09 s | 0,09 s | 11 |
| Pottercrull | 0,25 s | **0,28 s** | 25 |
| Carabina Krahe | 0,62 s | **1,05 s** | 48 |
| Disgregador | 0,85 s | **1,15 s** | 16 ×4 |

### Elegir la ranura vuelve a desenfundar

Estaba escrito en este documento que «elegir la ranura no desenfunda; desenfundar
es apuntar», y se cambia **a petición del usuario**: con cuatro armas, tener que
pulsar el botón derecho para ver cuál llevas hace la selección confusa. Ahora
`RefreshFromHotbar` llama a `Draw()` tras preparar el actor, y también si la
ranura elegida ya tenía el arma puesta pero enfundada.

### Comprobado en PIE

| Caso | Resultado |
|---|---|
| Elegir la ranura del arma | `HasEquippable` cierto y **`IsDrawn` cierto**, sin apuntar |
| Carabina, dos tiros seguidos | el primero sale, **el segundo no**; a los 1,25 s vuelve |
| Chapa del enemigo mirándolo | visible |
| Chapa **de espaldas a él** | **oculta** |
| Los tres cofres en partida | `SM_Chest`, 109 / 97 / 71 cm |
| Aviso de recoger | desde **180 cm**, antes 320 y más |

### El `!` que salía flotando junto al jugador

La chapa es un `UWidgetComponent` en espacio de **pantalla**, y eso se dibuja
proyectando la posición de mundo del enemigo. **Detrás de la cámara esa
proyección no significa nada**: el icono aparecía en un sitio cualquiera del
cuadro, que es lo que se veía pegado al casco del jugador.

`AEnemyBase::ActualizarChapa()` lo decide ahora mirando el producto escalar
entre la mirada de la cámara y la dirección al enemigo, con un temporizador a
10 Hz —la visibilidad depende de dónde mira el jugador, no de lo que le pase al
enemigo, así que no hay evento al que engancharse—. Se apaga al morir.

## Los enemigos: la jerarquía de la BRP

Especificación del usuario, vigente desde ahora para todo lo que se haga con
enemigos. **Aún no está implementada**; lo que sigue es el contrato que la
implementación tiene que cumplir, no una descripción de lo que hay.

**Una sola malla de uniforme para todos los humanos.** El rango no se modela:
se lee. Dos cosas lo distinguen a la vista, y las dos son baratas:

1. Un **Material Instance** con el emisivo del **búho** (pecho y hombro) y las
   tiras LED del anillo del cuello.
2. Una **hombrera modular** que se añade conforme sube el rango.

| Rango (`ERankBRP`) | Papel | Búho | Detalle | Amenaza |
|---|---|---|---|---|
| `Rekrut` | tropa base, láser estándar | gris/blanco apagado | silueta limpia | baja |
| `Unteroffizier` | explorador y tirador, jetpack ligero | azul cian | ojos del búho encendidos | media |
| `Feldwebel` | infantería de élite, escudo frontal | naranja/ámbar | alas + borde metálico | alta |
| `Wissenschaftler` | soporte: repara escudos y drones | verde esmeralda | anillo en órbita | alta, **prioritario** |
| `Kommandant` | mini-jefe de sector, arma experimental | rojo carmesí | alas abiertas + 2 chevrones | muy alta |
| `Direktor` | jefe de capítulo | dorado metálico | corona y laureles | jefe |
| `Versuchsobjekt` | jefes finales del capítulo 2 | violeta/magenta | insignia rota, palpitante | jefe |

Nombres, para cuando haya narrativa: Lukas Kepler-Daimler (Rekrut), Stefan
Humboldt-Braun (Unteroffizier), Markus Hertz-Porsche (Feldwebel), Dra. Clara
Hahn-Meitner (Wissenschaftler), Klaus Richter-Oberth (Kommandant), Werner
Heisenberg-Schopenhauer (Direktor), y las dos Valkirias —Goethe-Fermat
(telequinesis) y Beethoven-Ohm (ondas gravitacionales)—.

**`UEnemyRankDataAsset` guarda todo lo del rango**: `RankColor` (el emisivo del
búho y los LED), `bHasShoulderArmor`, `BaseHealth`, `BaseShield` y
`PrimaryDamageType`.

**Regla dura: ni la IA ni los materiales se acoplan al nombre del personaje.**
Todo sale del Data Asset del rango, de modo que configurar un enemigo nuevo sea
elegir un asset en el editor y nada más. Es la misma regla que ya rige la
gravedad (`UCelestialBodyDataAsset`) y el catálogo de ítems (`ItemID`): el dato
vive en un asset, no escrito en una clase.

`BaseShield` no existe todavía en `UHealthComponent`. Cuando entre, va ahí y no
en el enemigo, por la misma costura que mantiene el daño en un solo sitio de
cara a GAS en el capítulo 2.

## La guardia a dos manos estaba a 12 cm del arma

Reportado como «bug visual de la mano». No era el rig ni la animación: era el
**objetivo del apoyo izquierdo**, escrito como un punto fijo del mundo,
`(-0,13, -0,37, 1,21)`, mientras la muñeca derecha en guardia cae en
`(-0,25, -0,43, 1,25)`. Medido en el marco del hueso `hand_r` —X baja por el
mango, Y es el cañón, Z es lateral:

| Eje | Antes | Ahora |
|---|---|---|
| Lateral | **−12,1 cm** | **−6,5 cm** |
| Hacia el cañón | **−6,2 cm** | **+2,5 cm** |
| Por el mango | +3,9 cm | +3,5 cm |
| Separación entre muñecas | 14,1 cm | **7,8 cm** |

La palma **sí** apuntaba a la mano derecha (producto escalar 1,0), que es lo
que se comprobó en su día y por eso se dio por buena. Apuntar a algo que está
a 12 cm no es tocarlo: **una orientación correcta no dice nada de la
distancia**, y las dos hay que medirlas por separado.

El apoyo se define ahora **en el marco del hueso `hand_r`** (`APOYO_LOCAL` en
`dos_manos.py`), no en coordenadas de mundo. Así no puede volver a quedarse
atrás si la guardia se mueve.

### Y la guardia era de una mano: había que centrarla

Con el apoyo ya sobre el arma apareció el problema de debajo: el brazo
izquierdo quedaba al **97,7 % de extensión**, o sea tieso. No es del solver, es
anatomía — con los hombros a ±19 cm y brazos de 58,5 cm, llegar a un arma
sostenida 25 cm a la derecha del eje obliga a estirar el brazo entero.

El barrido lo dejó claro, y por eso se eligió el número en vez de tantearlo:

| Muñeca derecha en X | Extensión der. | Extensión izq. |
|---|---|---|
| −0,25 (la vieja) | 0,758 | **0,977** |
| −0,19 | 0,751 | 0,916 |
| **−0,14** (la nueva) | **0,673** | **0,852** |

`Art/Scripts/guardia_centrar.py` desplaza el objetivo de la muñeca derecha y
vuelve a resolver la cadena, con el mismo reparto por rampa que usa
`dos_manos.py` para que `A_Draw`, `A_Aim` y `A_Holster` sigan empalmando. La
rotación de mundo de `hand_r` se restituye después, que es lo que mantiene el
cañón a **0,0°** del frente.

**Importante: la rotación del torso no sirve para esto.** El `LayeredBoneBlend`
filtra en `clavicle_r` y `clavicle_l`, así que lo que se escriba en la columna
dentro de `A_Aim` no llega al juego. Solo cuentan los brazos de la clavícula
para afuera.

### El solver se contorsionó, y lo delató la captura

El primer intento de centrar la guardia salió con el brazo derecho retorcido.
La causa es de escala: la distancia se mide **en centímetros al cuadrado**
—cientos— y la penalización por separarse de la pose original pesaba **0,6**.
La penalización no frenaba nada, así que el solver era libre de encontrar
cualquier configuración del codo y la muñeca que alcanzara el punto.

El arreglo no es subir la penalización: es **acotar la corrección**. Los topes
pasan a ser relativos a los ángulos que ya tenía la pose, ±0,30 rad por eje, y
entonces la contorsión es imposible por construcción. Sobra margen: mover la
muñeca 11 cm con un brazo de 58 pide unos 0,19 rad en el hombro.

Se recuperó con `git checkout` del `.blend`. **Conviene commitear el `.blend`
antes de una tanda de scripts sobre él**, que es lo que hizo posible deshacer.

### Lo que sigue abierto en la guardia

- **Los dedos no cierran sobre el arma.** El rig tiene un nudillo por dedo, así
  que las dos manos se apoyan abiertas. Pide huesos nuevos en el esqueleto.
- **Nadie lo ha visto en partida todavía**, solo en render de Blender contra una
  caja que hace de arma.

## El cofre salía sin textura: material de anulación en la instancia

El `M_Chest` estaba bien y la ranura de `SM_Chest` apuntaba a él, pero los tres
cofres del mapa llevaban **`MI_Cofre` como `override_materials`** en el
componente —el plano liso de cuando el cofre era un cubo—, y una anulación de
instancia gana siempre sobre el material de la malla.

Es la tercera vez en este proyecto que muerde lo mismo: **un actor colocado
serializa sus propios valores y no escucha a la clase**. Pasó con la malla del
cofre, con el radio de la esfera de los pickups y ahora con el material.
Tocar el Blueprint no basta; hay que escribir actor por actor y guardar el
nivel.

## La rueda de la barra rápida, invertida

A petición del usuario. No es código: `IA_HotbarCycle` lleva ahora un
modificador **`Negate`** en su binding de `MouseWheelAxis` dentro de
`IMC_Default.DefaultKeyMappings`. No tenía ninguno.

## Las muertes, un 45 % más rápidas

`rate_scale` a **1,45** en las tres secuencias, que es un campo de la
`AnimSequence` y no exige resimular el ragdoll ni reexportar:

| Clip | Dura | En juego |
|---|---|---|
| `A_Astronaut_DeathKnees` | 2,833 s | **1,954 s** |
| `A_Astronaut_DeathBack` | 2,458 s | 1,695 s |
| `A_Astronaut_DeathSlump` | 1,625 s | 1,121 s |

`CorpseLifeSpan` baja de 3,5 a **2,6 s**, que sigue cubriendo a la más larga.

## La reorganización de carpetas

`Content/SpaceMount/` tenía carpetas duplicadas, una con espacios que el motor
ni leía, dos vacías y el input fuera del proyecto. Queda en **siete carpetas**:

```
Content/SpaceMount/
  Characters/   Astronaut/ (Animations por estado) y Enemies/
  Core/         GameMode, GameInstance, PlayerController, DA_ de cuerpos, SaveGame
  Environment/  Skybox/
  Input/        IMC_Default, IMC_MouseLook, Actions/ (16) y Touch/
  Maps/
  Systems/      Inventory/ (Props, Chests), Combat/ (Weapons), Crafting/
  UI/           Icons, Menu, Portraits, Style, Weapon
```

| Qué estaba mal | Qué se hizo |
|---|---|
| `Contenido planetas pruebas` (con espacios), **123 MB que el registro no lee** | a `Art/Source/Planetas/`, fuera de `Content/` |
| `Contenido_planetas_pruebas`, la gemela | vaciada y borrada |
| `IMAGENES`, arte de referencia dentro de `Content/` | a `Art/Source/Referencias/` |
| `Nueva carpeta` y `SpaceMount/Input/Actions`, vacías | borradas |
| Las 21 acciones de input en `/Game/Input`, fuera del proyecto | a `/Game/SpaceMount/Input` |
| `BP_Enemy_Dummy` y `BP_EnemyAI_Dummy` en `Systems/Combat` | a `Characters/Enemies/` |
| Los 5 `BP_Weapon_*` sueltos, con `Weapons/` ya creada al lado | a `Systems/Combat/Weapons/` |

### Borrar el skybox viejo tiene un orden, y uno de los seis no sobraba

El cielo son seis planos muertos desde que pasó a `SKY_Cupula`. Borrarlos pide
**instancias primero, material después, texturas al final**: al revés, cada
borrado deja referencias rotas y el editor abre el diálogo de «forzar
eliminación», que es justo lo que no hay que pulsar.

Comprobando referencias antes de cada borrado apareció lo que el diálogo no
decía: **`SKYGALAXY_front5` no era huérfana, la usa `WBP_MainMenu` como fondo
del menú principal.** Forzar la eliminación habría dejado el menú sin fondo. Se
conserva, renombrada a `UI/Menu/T_UI_MenuFondo`, que es donde le toca. Las
otras doce sí se fueron.

### La tabla de dependencias no se actualiza al renombrar

Tras mover todo, el registro daba **19 referencias rotas**. No lo estaban: los
objetos en memoria apuntaban bien —`IMC_Default` con sus 35 mapeos y **cero
acciones nulas**, todas en la ruta nueva—. Lo desfasado era la **tabla de
dependencias del paquete en disco**, que solo se reescribe al serializar.

`save_directory(only_if_is_dirty=True)` no los tocó porque renombrar a un
referenciado no los marca sucios. Hay que **forzar el guardado**
(`only_if_is_dirty=False`) y volver a escanear. Después: **0 rotas sobre 201
assets**.

Dos cosas más del camino:

- **`AssetTools.fixup_referencers` no existe en UE 5.9 desde Python.** La
  excepción abortó el script, pero todo lo anterior ya se había ejecutado: los
  movimientos estaban hechos. Los redirectores se limpian comprobando
  referencias y borrando los que no tienen ninguna.
- **Un redirector que el mapa apunta no se puede borrar hasta resavear el
  mapa.** `L_TestSandbox` sostenía el de `BP_Enemy_Dummy`.

### Rama `qa`

El repositorio solo tenía `main`. Ahora las tandas aterrizan en **`qa`** y
`main` recibe únicamente lo que pasa el pase de tester. Falta la regla de
protección de `main` en GitHub, que se pone desde la web.

## Shift: correr en el suelo, esquivar en el aire

Una sola tecla y el contexto decide. Dos teclas obligarían a aprender dos cosas
para lo que el jugador vive como «impulsarse», y la mochila propulsada es la
misma en los dos casos.

| Estado | Qué hace Shift |
|---|---|
| En el suelo | `MaxWalkSpeed` de **300 a 450** mientras se mantiene |
| En el aire | `UJetpackDashComponent::TryDash()`, un impulso lateral |

`IA_Sprint` está en `IMC_Default.DefaultKeyMappings` con **LeftShift y
RightShift**, y el reparto lo hace el `Started` del evento preguntando
`IsFalling` al `CharacterMovement`. El `Completed` devuelve los 300 **sin
condición**: si sueltas la tecla en el aire, al caer no puedes quedarte
corriendo a 450 para siempre.

`UJetpackDashComponent` no tiene Tick. El enfriado es una marca de tiempo que se
compara, y la cuenta de esquivas en el aire la reinicia `LandedDelegate` del
`ACharacter`, con guarda `IsAlreadyBound`.

| Propiedad | Valor |
|---|---|
| `DashImpulse` | 1100 |
| `DashUpImpulse` | 220 |
| `DashCooldown` | 1,1 s |
| `DashesPerAirborne` | 1 |
| `bOnlyWhileFalling` | cierto |

**El impulso sustituye la velocidad horizontal pero no la vertical.**
`LaunchCharacter(Impulso, true, false)`: con `bZOverride` la esquiva borraría la
caída y el personaje se quedaría flotando.

Comprobado en PIE llamando a los dos eventos de Enhanced Input del personaje,
no escribiendo la propiedad:

| Caso | Resultado |
|---|---|
| `MaxWalkSpeed` en reposo | 300 |
| Con Shift pulsado | **450** |
| Al soltar | **300** |
| `CanDash` cayendo | cierto |
| `TryDash` cayendo | **cierto** |
| Segunda esquiva sin tocar suelo | **falsa** |
| Enfriado que deja | **1,1 s** |

**Una trampa de medida: `LaunchCharacter` e `IsFalling` en el mismo fotograma.**
El primer intento lanzó al personaje hacia arriba y preguntó acto seguido si
caía: `IsFalling` devolvió **falso**, porque el modo de movimiento no cambia
hasta la siguiente actualización, y con `bOnlyWhileFalling` el dash se negó sin
que nada estuviera mal. Para medirlo hay que poner `MOVE_FALLING` a mano.

## R recarga si llevas arma, y cura si no

`IA_UseItem` ya existía para los botiquines. Ahora mira primero si hay un arma
desenfundada: si la hay, llama a `TryReload()`, que purga el calor; si no, sigue
siendo el botiquín de siempre.

Es la tecla que todo el mundo busca para recargar, y empuñando un arma no hay
nada que «usar». `TryReload` devuelve `false` si el arma está fría, así que
pulsarla de más no hace nada.

## Los siete rangos de la BRP, ya como assets

La especificación del usuario está más arriba; esto es lo que existe en el
proyecto. Siete `UEnemyRankDataAsset` en
`Characters/Enemies/Ranks/`, y `BP_Enemy_Dummy` lleva puesto `DA_Rank_Rekrut`.

| Asset | Vida | Escudo | Vista / pierde | Cadencia | Arma |
|---|---|---|---|---|---|
| `DA_Rank_Rekrut` | 60 | 0 | 1100 / 1400 | 1,8 s | `BP_Weapon_EnemyLaser` |
| `DA_Rank_Unteroffizier` | 75 | 0 | 1800 / 2300 | 3,0 s | `BP_Weapon_E_Carabina` |
| `DA_Rank_Feldwebel` | 150 | 75 | 1200 / 1600 | 0,8 s | `BP_Weapon_E_Avispa` |
| `DA_Rank_Wissenschaftler` | 90 | 50 | 1400 / 1800 | 2,4 s | `BP_Weapon_EnemyLaser` |
| `DA_Rank_Kommandant` | 300 | 100 | 1600 / 2100 | 1,6 s | `BP_Weapon_E_Disgregador` |
| `DA_Rank_Direktor` | 800 | 250 | 2000 / 2600 | 1,4 s | `BP_Weapon_E_Carabina` |
| `DA_Rank_Versuchsobjekt` | 1000 | 200 | 2000 / 2600 | 1,4 s | `BP_Weapon_E_Disgregador` |

**Rekrut lleva los mismos números que el enemigo ya tenía.** Enchufarlo no
cambia el balance, así que lo que se prueba es el camino —que `AplicarRango`
corre y escribe— y no una mezcla de camino nuevo y balance nuevo.

### A los enemigos no se les da el arma del jugador

`BP_Weapon_E_*` son hijas de las del jugador, en
`Systems/Combat/Weapons/Enemy/`. Darles la carabina tal cual sería **48 de daño
sin dispersión**: tres tiros y estás muerto. Y peor, esas armas pintan números
de daño, que saldrían flotando sobre la cabeza del propio jugador.

| Arma enemiga | Daño | Cono | Cadencia | Números |
|---|---|---|---|---|
| `BP_Weapon_E_Carabina` | 16 | 3,5° | 2,2 s | no |
| `BP_Weapon_E_Avispa` | 5 | 4,5° | 0,18 s | no |
| `BP_Weapon_E_Disgregador` | 7 ×4 | 7,0° | 1,6 s | no |

Las tres llevan además retroceso y sacudida de cámara a **cero**: esas dos
cosas mueven la cámara del jugador, y un enemigo no tiene cámara que mover.

**El binding de Python quita la `b` de los booleanos.** `bShowDamageNumbers` se
escribe `show_damage_numbers`; con `b_show_damage_numbers` la propiedad «no
existe». Es fácil perder una ronda con esto porque el nombre parece el correcto.

## El aviso de arma sobrecalentada

`AvisoCalor` es un `TextBlock` anclado al **0,40 de alto, centrado**: justo
encima de la mira. No va en la esquina del medidor a propósito — cuando el arma
se niega a disparar el jugador está mirando al enemigo, no a su HUD.

Se enciende en `AlCambiarCalor`, que ya recibía `bSobrecalentada`, y se apaga
también desde `MostrarArma(false)`, para que enfundar con el arma caliente no
deje el cartel colgado.

**El tope de disparos se baja en el CDO, no en la instancia.**
`ShotsBeforeOverheat` es `EditDefaultsOnly`, así que para sobrecalentar un arma
en una sola llamada hay que escribirlo en el CDO de su clase y devolverlo
después. Sin eso hacen falta tantas llamadas como disparos: las trece seguidas
de un script caen en el mismo fotograma y **las frena la cadencia, no el
calor** — de la Avispa salió **una** de trece.

| Comprobado en partida | Resultado |
|---|---|
| Recoger el arma del suelo | ranura 0, `HasEquippable` cierto |
| Elegir la ranura | `IsDrawn` **cierto**, sin apuntar |
| Disparar con el tope en 1 | `IsOverheated` cierto, 4,2 s de enfriado |
| El cartel en pantalla | **«ARMA SOBRECALENTADA»** en ámbar sobre la mira |
| El bloque del arma | «Avispa MK-II» con **su** silueta, no la del blaster |

### Lo que esta tanda deja abierto

- **No hay estado de sprint en el AnimBP.** A 450 el BlendSpace se queda en el
  tope de correr, así que el patinaje sube de 2× a 3×. El clip `A_Sprint` está
  exportado y sin usar; hace falta un estado propio, porque `BlendSpace1D` es
  de solo lectura desde Python y no se le puede añadir una muestra.
- **El relleno apagado del medidor sigue igual.** Cambiarlo pide rehacer
  `M_UI_ArmaCalor`: `Material.expression_collection` no está expuesto en UE 5.9,
  así que a un material que ya existe no se le pueden tocar los nodos.
- **Ni Shift ni R se han pulsado de verdad.** La sesión es remota —el clic en
  segundo plano se rechaza y la captura de pantalla completa devuelve 0×0—, así
  que todo se ejerció llamando a los eventos de Enhanced Input del personaje,
  que es el eslabón más cercano al teclado alcanzable desde Python.
- **Los seis rangos que no son Rekrut no los usa nadie.** Son assets inertes
  hasta que alguien cree el Blueprint de enemigo que los lleve.
- **`BaseShield` y `PrimaryDamageType` no los consume nada todavía.**
  `UHealthComponent` no tiene escudo; cuando lo tenga, va ahí y no en el
  enemigo, por la misma costura que mantiene el daño en un solo sitio.
- **El color del rango y la hombrera tampoco se leen.** Están en el asset, pero
  ningún Blueprint de enemigo los aplica al material ni monta la pieza.
- **Una chapa de enemigo salió enorme en la captura**, arriba a la izquierda.
  El widget va en espacio de pantalla y no tiene tope de tamaño, así que un
  enemigo muy cerca la dibuja gigante. Queda por confirmar y acotar.

## La esquiva era un vuelo de veinte metros

Reportado como «el dash esta muy exagerado, con la gravedad te saca volando».
Los dos numeros lo confirman antes de tocar nada:

| Impulso vertical | Segundos extra en el aire en la Luna |
|---|---|
| 220 cm/s | `2·220/162` = **2,7 s** |

Y 1100 cm/s de lateral durante ese tiempo son **23,8 m** si esquivas al
despegar. No es una esquiva, es un planeo.

### La causa de fondo: nadie frena el impulso

`LaunchCharacter` suelta una velocidad y ya está. En la Tierra el rozamiento y
el control aéreo la disipan; en la Luna no hay aire y `AirControl` es 0,15, así
que esa velocidad **se conserva hasta tocar suelo**. Por eso bajar el número a
secas no arregla nada: solo cambia cuántos metros vuelas.

La esquiva es ahora una **ráfaga con corte**. El impulso sigue siendo alto —es
lo que la hace sentirse seca— pero a `DashDuration` se recorta la horizontal a
`DashEndSpeedFraction`. Va por temporizador, no por Tick.

| Propiedad | Antes | Ahora |
|---|---|---|
| `DashImpulse` | 1100 | **900** |
| `DashUpImpulse` | 220 | **0** |
| `DashDuration` | — | **0,22 s** |
| `DashEndSpeedFraction` | — | **0,15** |
| `DashCooldown` | 1,1 s | 0,9 s |

**El corte es solo horizontal.** Recortar también la vertical sería frenar la
caída, y el jugador leería eso como que la gravedad cambia al esquivar.

Medido en PIE con un salto de verdad y la esquiva en el ápice:

| | Resultado |
|---|---|
| Altura del ápice | **91,2 cm** (la teoría lunar da 94,5) |
| Velocidad horizontal a 0,02 / 0,15 / 0,22 s | **900 / 900 / 900** |
| A partir de 0,28 s | **135**, el 15 % exacto |
| Recorrido total | **3,38 m** |
| Tiempo hasta el suelo | **1,18 s** |

### El aviso: golpe de cámara y fogonazo

Sin señal, la esquiva se siente como un empujón raro: el personaje se mueve y
nada dice por qué. Las dos señales **no tocan la física**:

- `UAimCameraComponent::Golpe(CameraKick)`, el mismo que ya usaba el disparo.
- Un `UPointLightComponent` cian a la espalda (`FlashOffset`), que se enciende
  al esquivar y lo apaga el mismo temporizador que corta la ráfaga.

La luz se crea en el constructor y nace apagada, como las del disparo de
`AWeaponBase`: generar componentes en caliente cuesta, y una luz apagada no
pinta nada.

## Los números de daño salían en espejo

`bMediaVuelta` existía justamente como «interruptor para corregirlo si sale del
revés», y estaba en **`true`**. La cara legible del `UTextRenderComponent` es la
contraria a la que supone el código, así que con la media vuelta puesta el
número se leía reflejado. Puesto a **`false`** en `BP_DamageNumber` —un
Blueprint, así que no hace falta recompilar— y comprobado en captura: un **62**
en ámbar, legible.

**El giro sí existía.** Conviene no repetir el diagnóstico fácil de «nadie los
mira a la cámara»: `ADamageNumberActor::MirarCamara()` corre en `BeginPlay` y en
cada `Tick`. Lo que estaba mal era el signo, no la ausencia.

### Cómo medir algo que dura menos que una llamada MCP

PIE **se cierra solo a los 25 s**, antes de que llegue la siguiente llamada del
servidor, así que el patrón de «arranco PIE en una llamada y mido en la
siguiente» dejó de funcionar. La salida es medir **desde dentro del tick del
editor**: `unreal.register_slate_post_tick_callback(fn)` con una máquina de
fases y el resultado escrito a un JSON del scratchpad, que luego se lee con
`cat`.

Tres trampas de ese camino, las tres mudas:

- **Una excepción dentro del callback no sale por ningún sitio.** El primer
  intento se quedó «agotado en fase 1» sin más; envolviendo el paso en un
  `try/except` que guarda el `traceback` apareció la causa real:
  **`World.get_time_seconds()` no existe**, es `GameplayStatics.get_time_seconds(w)`.
- **`LaunchCharacter` e `IsFalling` en el mismo fotograma se contradicen**: el
  modo de movimiento no cambia hasta la siguiente actualización, así que hay
  que saltar de verdad y esperar al ápice, o poner `MOVE_FALLING` a mano.
- **Colocar un blanco «delante de la cámara» lo mete bajo tierra** si la cámara
  mira hacia abajo: con `pitch −10°`, 750 cm de rayo dejaron al enemigo a
  z = −133 y el disparo dio al terreno. Hay que poner el cabeceo a cero y dejar
  un tic para que el brazo de cámara siga al control.

## El sprint tiene estado propio

`Shift` subía `MaxWalkSpeed` a 450 pero el BlendSpace se quedaba clavado en el
tope de correr, así que el patinaje pasaba de 2× a 3×. Ahora hay un estado
`Sprint` en la máquina `Locomotion`, con `A_Astronaut_Sprint` en bucle.

| Transición | Regla | Mezcla |
|---|---|---|
| Moving → Sprint | `bCorriendo` y `Speed > 10` | 0,18 s |
| Sprint → Moving | no `bCorriendo` o `Speed <= 10` | 0,18 s |
| Sprint → JumpStart | `bIsFalling` | 0,1 s |

**`bCorriendo` sale del MODO, no de la velocidad.** Shift sube `MaxWalkSpeed`
de 300 a 450 de golpe, así que es un dato discreto y estable; un umbral sobre
la velocidad real haría entrar y salir del estado cada vez que la rozaras, que
es exactamente el parpadeo por el que andar y correr se juntaron en un
BlendSpace en su día.

Y se lee del `CharacterMovement`, **sin castear al personaje**: este AnimBP lo
comparten el jugador y el enemigo, y el enemigo va a 160, así que nunca pasa el
umbral sin que haya que preguntarle quién es.

### El clip no representa un sprint, y eso hay que saberlo

Medida la zancada en Blender, con el mismo método que andar y correr:

| Clip | Zancada | Respecto a correr |
|---|---|---|
| `A_Walk` | 78,8 cm | 0,88× |
| `A_Run` | 89,2 cm | 1,00× |
| `A_Sprint` | **99,4 cm** | **1,11×** |

Un 11 % más de zancada no es un sprint: es la misma carrera un poco más
abierta. Por eso el estado **por sí solo casi no quita patinaje**, y de momento
lo que los separa es la cadencia: `rate_scale` de `A_Astronaut_Sprint` a
**1,4**, que sube la velocidad que el clip representa de ~163 a ~228 cm/s y
deja el patinaje a 450 en **1,97×** — el mismo nivel que el proyecto ya aceptó
para correr (300/146 = 2,05×).

**El clip nacía sin bucle.** `loop` estaba en `false` en la secuencia
importada; puesto a `true`.

Comprobado en PIE llamando al evento de Enhanced Input, no escribiendo la
propiedad:

| | Resultado |
|---|---|
| `MaxWalkSpeed` antes / justo después de Shift | 300 → **450** en el mismo tic |
| `bCorriendo` en el AnimBP | **true** desde el primer tic y durante 30 |
| Velocidad real alcanzada | **450 cm/s** |
| Con el personaje quieto | `bCorriendo` **false** |

**Un aviso sobre el `save` del AnimBP justo tras reconstruir el grafo.** La
primera llamada a `save_asset` reventó con *«Accessed None … K2Node_DynamicCast_AsCharacter
en algo distinto de una UClass»*: es el CDO reinstanciándose y evaluando
`BlueprintUpdateAnimation` sin peón. Repetida la llamada, compila y guarda
limpio. No es un fallo del grafo.

## La escena estaba oscura: no era el material, era la exposición

El astronauta salía casi negro y llevaba tandas anotado como cabo suelto. Dos
pruebas descartan lo primero que uno piensa:

- En git, `Characters/Astronaut/Textures/` y `Materials/` **no tienen un solo
  cambio desde `ae55db4`**, el commit en que el personaje entró al repositorio.
- En el editor están bien: `SK_Astronaut` → `M_Astronaut_Body`, BaseColor en
  sRGB/`TC_DEFAULT`, Normal en `TC_NORMALMAP`, y Roughness y Metallic en
  `SRGB=false` + `TC_MASKS`.

Eran **tres cosas del nivel**, y ninguna daba error:

| Qué | Antes | Ahora |
|---|---|---|
| SkyLight | **no había ninguna** | `SkyLight_Nebulosa`, móvil, cubemap del pack, intensidad 3,2 |
| Sol | intensidad **1,2** | **7,0**, móvil, (255, 250, 240) |
| Exposición | automática | **clavada** con un `PostProcessVolume` sin límites |

**La exposición es la que más pesaba, y la pista vino del propio pack.** Sus
mapas de ejemplo (`HDRI_Example_Map`) **no llevan SkyLight ninguna**; lo que
llevan es un `PostProcessVolume` ilimitado con `min = max = 1,0` y bias 1,0.
Con el terreno lunar blanco quemado, la exposición automática cierra el
diafragma para ese blanco y **oscurece todo lo demás**: el personaje salía
negro por culpa del suelo, no por falta de luz sobre él.

Visto en partida: con la exposición clavada se leen los paneles claros del
traje, la mochila y los detalles naranjas.

### El cielo: cubemap por dirección, no el Blueprint del pack

`BP_Star_Dome` se probó y **no se dibuja en este mapa**. Dos motivos medidos:

- Su componente viene con escala relativa **1e9**: radio de 500.000 km, que es
  lo que pide el mapa del pack —donde el agujero negro está a 1e13— pero queda
  fuera del plano lejano en un sandbox normal.
- Bajado a 15 km seguía negro, y leyendo el componente sus materiales salen
  **vacíos**: el Blueprint pinta con un `MID` que crea él, y ese MID no
  sobrevive fuera de su contexto.

La salida es la que este proyecto ya tenía documentada y funcionando:
`M_Skybox_Cube`, **sin iluminar y a dos caras**, con un
`TextureSampleParameterCube` alimentado por `CameraVectorWS` y multiplicado por
un parámetro `Brillo` (1,6), sobre una esfera del motor a 150 km, sin colisión
y sin sombras. Muestrear por dirección **no tiene costuras porque no hay
aristas**, que era el defecto de los seis planos de antes.

El cubemap es `TC_Skybox_01` del pack, y es además el que lee la SkyLight
(`SLS_SPECIFIED_CUBEMAP`), así que el relleno de la escena tiene el color del
cielo que se ve.

### Lo que esto deja abierto

- **El pack pesa 1,7 GB**, y `TC_Skybox_01` solo **310 MB**. No se ha subido al
  repositorio: `.git` ya pesa 1,8 GB y esto lo doblaría. Mientras no se suba,
  quien clone el proyecto verá el cielo negro. Las salidas son subir solo el
  cubemap que se usa, o reimportarlo a menor resolución.
- **El terreno sigue blanco quemado.** Ya no arrastra al personaje con él
  porque la exposición está clavada, pero el material del suelo sigue siendo
  demasiado claro para la Luna.
- **El aviso de «conjunto de transmisión de textura supera el presupuesto»**
  sale en pantalla en PIE, y es de las texturas del pack.

## El suelo de regolito y las tres armas en el botín

### El terreno era el material gris por defecto del motor

Los siete `Floor*` del sandbox son cubos con **`BasicShapeMaterial`**, el
material blanco de `/Engine/BasicShapes`. Eso es lo que llevaba tandas
saliendo «blanco quemado» en cada captura. Ahora llevan `M_Regolito`
(`Environment/Terrain/`), con color base **0,075** y rugosidad 0,93.

**Bajar el albedo no bastó: el suelo salía rosa.** Con la luz de cielo leyendo
el cubemap de nebulosa, el relleno ambiente es magenta y tiñe el regolito. Se
corrige en la luz, no en el material: `light_color` neutro (205, 210, 225) e
intensidad de 3,2 a **1,1**, con el sol subiendo de 7,0 a **9,0** para que
mande él. El cielo se sigue viendo magenta porque lo pinta el domo; lo que deja
de ser magenta es la luz que cae sobre el terreno.

### Las tres armas nuevas ya se consiguen jugando

Estaban solo como pickups delante del punto de aparición, que es justo el fallo
que este documento ya tenía escrito: *una funcionalidad no está probada hasta
que se puede alcanzar jugando*.

| Arma | De dónde sale | Probabilidad |
|---|---|---|
| Carabina Krahe | `Cofre_Taller` | **1,0** |
| Avispa MK-II | `Cofre_Aleatorio` | **1,0** |
| Disgregador de plasma | botín de `BP_Enemy_Dummy` | **0,2** |

Las dos de cofre van a probabilidad 1 para que se encuentren seguro; la pesada
es un botín raro, que es lo que le pega.

### Dos trampas de Python que costaron una tanda entera

**`EditorAssetLibrary.save_asset(ruta)` devolvió sin error y NO escribió el
fichero.** `M_Regolito` existía en el editor, el nivel lo referenciaba y en
disco no había ni la carpeta; `BP_Enemy_Dummy` se quedó con la fecha de tres
horas antes. Lo que sí escribe es **`save_loaded_asset(objeto)`**. Comprobado
con `os.path.getmtime`, no con el booleano que devuelve el guardado: es la
regla de siempre del proyecto, el `true` no es la comprobación.

**Ningún listado de actores los ve todos.** `EditorActorSubsystem.get_all_level_actors()`
devolvió 38 actores y encontró los suelos y los cofres; `GameplayStatics.get_all_actors_of_class`
devolvió 45 y no casó ninguna etiqueta, pero es el único que ve el `SkyLight` y
el `DirectionalLight`. Hay que usar los dos, cada uno para lo suyo.

**Y un nivel guardado puede apuntar a un asset que no está en disco.** Pasó
aquí: el `.umap` con los siete suelos repintados referenciaba un material que
nunca se escribió. Antes de commitear un mapa, comprobar que los assets nuevos
que referencia existen como fichero.

## La barra rápida son 6 casillas, y dos son solo para armas

La barra eran nueve casillas generales y `AddItem` las llenaba **por orden
desde la cero**, así que recoger chatarra te ocupaba la primera ranura y el
arma acababa donde cayera. La barra es lo que empuñas, y lo único que se
empuña de verdad son armas.

| | Antes | Ahora |
|---|---|---|
| `HotbarSize` | 9 | **6** |
| Ranuras reservadas a armas | — | **2** (las 0 y 1) |
| Dónde cae lo que recoges | primera casilla libre, o sea la barra | **la mochila**, de la 6 en adelante |

`SlotAcceptsItem(Indice, Item)` es el único sitio que decide, y lo llaman los
tres caminos por los que un objeto puede entrar en una casilla: `AddItem` (a
través de `FindFirstEmptySlotFor`), `MoveSlot` y `TransferSlotToIndex`. Con la
comprobación en un solo sitio no puede pasar que arrastrando cuele lo que al
recoger se rechaza.

**`MoveSlot` mira los dos sentidos, no uno.** Mover es también intercambiar:
sin comprobar el ítem que vuelve a la casilla de origen, arrastrar un
consumible sobre el arma de la ranura 0 lo metería ahí por la puerta de atrás.

**Las ranuras generales de la barra siguen siendo el último recurso.** Si la
mochila se llena, `FindFirstEmptySlotFor` cae a las casillas 2-5 antes que
devolver «no cabe»: perder el objeto sería peor que ensuciar la barra. Lo que
no hace nunca es usar las dos de arma para otra cosa.

Las teclas 7, 8 y 9 ya no hacen nada y no hizo falta tocarlas:
`SetSelectedHotbarSlot` ya ignoraba los índices fuera de la barra.

| Comprobado en PIE | Resultado |
|---|---|
| Tamaño de la barra | **6**, con 2 de arma |
| Un recurso en la ranura 0 | **rechazado** |
| El mismo en la ranura 3 | aceptado |
| Recoger chatarra x5 | cae en la casilla **6**, la mochila |
| Recoger la primera arma | ranura **0**, y se empuña sola |
| Recoger la segunda | ranura **1** |

Como el cofre reparte con `AddItem`, lo que sacas de un cofre va también a la
mochila sin tocar nada más: era el mismo fallo con otra puerta de entrada.

## El aviso de recoger no cambiaba entre objetos amontonados

Con tres montones pegados, el aviso se quedaba clavado en uno aunque mirases a
otro. No era el widget: era `GetBestInteractable`.

Los tres caían dentro de `AlwaysReachDistance` (150 cm), así que los tres eran
«preferidos» y **el desempate acababa siendo la distancia**. El más cercano
ganaba mirases donde mirases.

Ahora hay dos categorías y cada una tiene su propio criterio:

| Categoría | Gana |
|---|---|
| Lo que miras (coseno ≥ `ViewDotThreshold`) | el **más centrado en la mira** |
| Lo que no miras pero tienes al lado | el más cercano |

Un candidato mirado sigue ganando a uno que no lo está, que es lo que ya hacía.
Lo que cambia es que entre varios mirados decide el ángulo y no la distancia.

| Comprobado en PIE | Resultado |
|---|---|
| Mirando al montón a **57 cm** | ese |
| Mirando al de **124 cm**, más lejos | **ese**, no el cercano |

Que gane el lejano al mirarlo es justo la prueba: antes la distancia mandaba.

## La cámara: tres arreglos que venían del mismo sitio

Elegir la ranura volvió a desenfundar, y eso tuvo un efecto que no se previó:
el encuadre «arma fuera» dejó de ser un estado de paso y pasó a ser **el
normal**, porque basta con llevar un arma para estar en él. A 320/80 contra
400/90 de cadera, el juego entero se veía con zoom.

| | Antes | Ahora |
|---|---|---|
| `ArmLengthReady` / `FovReady` | 320 / 80 | **370 / 86** |
| `SocketOffsetReady` | (0, 20, 8) | **(0, 14, 6)** |

### Correr abre el plano

`SetSprinting(bool)` suma `SprintArmBonus` (45 cm) y `SprintFovBonus` (7°) al
encuadre que toque. **No es un cuarto estado y eso importa**: se puede correr
con el arma fuera y con ella guardada, así que un estado propio tendría que
pisar a los otros dos y acabarían peleándose. Apuntando no se aplica: ahí el
plano tiene que ser exacto.

Abrir el plano y alejar la cámara es lo que da sensación de velocidad;
acercarla la quitaría.

### El offset de apuntado ya no es un número fijo

Era el fallo de las armas cortas: el desplazamiento lateral valía 28 cm
**pasara lo que pasara**, pero el semiancho del cuadro encoge con el brazo. Un
arma que cierra el plano a 200 dejaba al personaje mucho más al borde que una
que lo deja en 300, con el mismo número.

Ahora el offset va proporcional, `SocketOffsetAim × (Brazo / ArmLengthAim)`,
acotado a [0,5, 1,6]. Así el personaje cae en la misma fracción del cuadro con
cualquier arma.

## Los números de daño estaban en el mundo, y por eso se veían borrosos

`UTextRenderComponent` rasteriza el texto a un tamaño fijo y luego la
perspectiva lo escala, así que a cualquier distancia que no sea la suya sale
blando. Lo que hacen los shooters es dibujarlos en **espacio de pantalla**,
proyectando el punto de impacto: el texto se rasteriza al tamaño al que se ve.

`ADamageNumberActor` pasa a llevar un `UWidgetComponent` en `EWidgetSpace::Screen`
con `WBP_DamageNumber` dentro, y `UDamageNumberWidget` expone el gancho
`Pintar(Cantidad, Color, Escala)`, que implementa el Blueprint como el resto de
la UI del proyecto.

El actor conserva lo suyo —subida, deriva, desvanecido y vida corta—; lo único
que cambia es quién dibuja. `MirarCamara` desaparece: un widget de pantalla no
necesita orientarse. En su lugar hay `DelanteDeLaCamara()`, porque **un widget
de pantalla detrás de la cámara proyecta a cualquier sitio**: es exactamente el
fallo que ponía la chapa del enemigo junto al casco del jugador.

## La API de UMG desde Python: la buena es el subsistema

Este documento ya decía que `widget_tree` no está expuesto. Resulta que casi
nada del árbol lo está, y se pierden rondas enteras probando:

| Lo que NO funciona | Qué devuelve |
|---|---|
| `WidgetBlueprint.parent_class` | «Failed to find property» |
| `WidgetTree.root_widget` | «Failed to find property» |
| `WidgetBlueprintGeneratedClass.get_super_class()` | no existe |
| `unreal.WidgetBlueprintLibrary` | no está expuesto |

Lo que sí funciona es **`UMGEditor.WidgetBlueprintEditorSubsystem`**, y tiene
todo lo que hace falta:

| Función | Para qué |
|---|---|
| `create_widget_blueprint(folder_path, asset_name, parent_class)` | crear el asset |
| `create_and_add_widget(wbp, clase, nombre, padre=None, indice=-1)` | añadir al árbol; sin padre y sin raíz, **es** la raíz |
| `get_widgets(wbp)` | el árbol entero en profundidad, en orden de ranura |
| `move_widget`, `remove_widget`, `rename_widget`, `wrap_widgets` | reordenar sin tocar el paquete a mano |
| `toggle_widget_as_variable(wbp, widget, is_variable)` | exponerlo al grafo |

Para saber el padre de un widget Blueprint, **instanciar y preguntar**:
`isinstance(unreal.get_default_object(wbp.generated_class()), unreal.LaClase)`.

Dos trampas más de esta tanda:

- **El servidor MCP rechaza `import` dentro de una función**: «imports must be
  at the top level of the script». Todos los `import` arriba, incluido
  `traceback`.
- **Tras crear un asset por script, el registro dice que no existe** mientras
  el disco dice que sí: `does_asset_exist` devuelve falso y `create_*` falla
  con «The path already exists». Se arregla con
  `scan_paths_synchronous([carpeta], True)` y cargando con `load_object`.

## Las miras: una por familia de arma

Cuatro texturas de 256², generadas por `Art/Scripts/reticulas.py` con el mismo
método que los iconos del inventario —funciones de distancia rasterizadas al
cuádruple y bajadas después, que es el antialias—. Blanco roto con alfa, sin
color.

| Familia | Mira |
|---|---|
| Pistola | punto y cuatro marcas cortas |
| Fusil | cruz fina y larga con hueco al centro |
| Subfusil | cuatro corchetes de esquina |
| Pesada | cuatro arcos, que son el cono de los perdigones |

**Los dos brazos de cada esquina tienen que compartir el vértice.** El primer
intento los dibujó cruzados y salieron cuatro cruces pequeñas en vez de cuatro
corchetes; se vio componiendo las cuatro sobre el gris del terreno, que es como
se juzga una mira, no sobre fondo transparente.

`AWeaponBase::AimReticle` es `TSoftObjectPtr<UTexture2D>` y `GetAimReticle()`
carga **síncrono**, por lo mismo que la silueta del medidor de calor: la mira se
pinta en el fotograma en que desenfundas, no un rato después.

## Las dos ranuras grandes son de equipo de mano, no solo de armas

`SlotAcceptsItem` admite `Weapon` **y** `Tool`. El taladro y el pico de minería
se empuñan igual que un arma, así que el día que entren no hay que tocar nada.

## La barra: dos rejillas, no una

Las dos primeras casillas son equipo de mano y las otras cuatro, generales.
Eso no se puede pintar con una sola `UniformGridPanel`: una rejilla uniforme da
a **todas** las celdas el mismo ancho, así que ni el doble de tamaño ni un
hueco solo entre la 2 y la 3 caben ahí de ninguna manera.

```
HotbarPanel (Border)
└ HotbarFila (HorizontalBox)
  ├ HotbarGridArmas (UniformGridPanel)   celda 128×128, 30 px de margen derecho
  └ HotbarGrid      (UniformGridPanel)   celda 64×64, las cuatro generales
```

`RefrescarBarra` reparte mirando `GetWeaponSlots()`, no un número escrito: las
de índice menor van a la rejilla de armas con su propia columna, y el resto a
la general con la columna corrida (`índice − tope`). Si mañana hay tres ranuras
de equipo, el reparto sale solo.

**El envoltorio se hizo con `wrap_widgets`, no reparentando a mano.** Un
`Border` admite un hijo y ya lo tenía; envolver el que hay en un
`HorizontalBox` es lo único que no rompe la referencia que el grafo ya usaba.

## `bUnique` eran dos reglas metidas en una

Significaba a la vez «no apila» y «solo una en toda la mochila». Lo segundo
estaba de más: llevar dos pistolas iguales, una en cada ranura de equipo, es
normal en cualquier juego; lo que no tiene sentido es que se fusionen en una
pila de dos.

Ahora `bUnique` es **solo** «una unidad por casilla», y el reparto genérico ya
hace eso con `MaxStack` a 1. Desaparecen los tres `HasItemInstance` de
`TransferSlotToIndex`, el caso aparte de `AddItem` y el de
`GetAcceptableAmount`, que ahora cuenta casillas como cualquier otro ítem.

El `MaxStack` se deriva (`bUnique ? 1 : Item->MaxStack`) en vez de confiar en
el dato: el aviso del data asset es solo un aviso de editor, y un asset viejo
con `bUnique` y `MaxStack` 5 habría apilado armas sin que nada fallara.

## El número de daño se ata por `BindWidget`, no por evento

El primer montaje expuso `Pintar` como `BlueprintImplementableEvent` para que
lo implementara el Blueprint, como el resto de la UI. No salió: el grafo de un
widget recién creado **nace vacío** y montarle un evento por DSL es terreno
resbaladizo.

La salida es `UPROPERTY(meta = (BindWidget)) UTextBlock* Cifra` y `Pintar` con
cuerpo en C++. Son dos líneas, y la gracia está en que **falla en compilación**
si el Blueprint no tiene un widget llamado `Cifra`: mejor un error que un
número que no se pinta y nadie sabe por qué.

La escala va en `SetRenderScale`, no en el tamaño de la fuente: cambiar la
fuente obliga a Slate a rasterizar un glifo nuevo justo en el fotograma del
impacto, que es cuando menos conviene.

## El sandbox, por zonas

Todo estaba amontonado alrededor del punto de aparición, con las esferas de
interacción solapándose unas con otras —en el visor se veía como una maraña de
círculos rojos— y sin sitio para probar nada por separado. Ahora va repartido a
lo largo del eje Y, que es el lado largo del suelo (8.000 cm):

| Zona | Y | Qué hay |
|---|---|---|
| 1 — Aparición | 0 | las cuatro armas, consumibles y recursos sueltos |
| 2 — Crafteo | −1.700 | el banco y sus seis materiales en dos filas |
| 3 — Cofres | −3.300 | las tres cajas, separadas 550 cm |
| 4 — Campo de tiro | −4.700 a −5.400 | los cinco enemigos, a distancias distintas |

Entre zona y zona hay más de 1.200 cm: lo bastante para que la esfera de una no
se cuele en la de al lado y para probar un sistema sin que el resto estorbe.

## Las esferas de recogida eran el triple de lo que decían

El radio se guarda **sin escalar** y la esfera que cuenta es radio × escala del
actor. Con props de escala 1,67 o 1,98 —el vial y el lingote— el mismo número
producía esferas del doble y del triple, de ahí la maraña.

Ahora se fija el radio de **mundo** a 95 cm dividiendo por la escala de cada
uno, y las mallas pasan a **sin colisión**: un objeto del suelo se recoge, no se
empuja, y frenar al personaje al pasar por encima no aporta nada.

| | Antes | Ahora |
|---|---|---|
| Radio de mundo | 150 cm | **95 cm** |
| Colisión de la malla | bloqueaba al peón | **ninguna** |
| Par de objetos más cercano | se solapaban | **260 cm** |

## La cámara de cadera: más lejos y más centrada

Con el arma en la mano el encuadre ya era el correcto, pero el de cadera dejaba
al personaje pegado al borde izquierdo y tan cerca que sacar el arma apenas se
notaba.

| | Antes | Ahora |
|---|---|---|
| `TargetArmLength` del brazo | 400 | **460** |
| `SocketOffset` | (0, 0, 0) | **(0, −18, 28)** |

La Y negativa mueve la cámara a la **izquierda**, así que el personaje se corre
hacia el centro del cuadro. Va en el Blueprint y no en el componente porque
`UAimCameraComponent` lee los valores de reposo del `SpringArm` en `BeginPlay`:
lo que se escriba en C++ lo pisa el Blueprint.

**`BP_Astronaut` no tiene cámara ni brazo**, y por eso no sale en esta tabla. Es
el `ACharacter` limpio de referencia; el peón que juega es
`BP_ThirdPersonCharacter`, que es donde hay que mirar cuando la cámara no
aparece en el panel de componentes.

## El banco de trabajo se abría con F

La F filtraba por «el objetivo lleva un `UInventoryComponent`». El cofre lleva
uno, así que quedaba fuera y solo abría con E, como debe. **El banco no lleva
ninguno**, así que se colaba por el filtro y la F lo abría.

La salida fácil era castear a `ACraftingStationBase`, y se descartó por la
regla 2 del proyecto. `RecogerDelSuelo` pregunta ahora por la interfaz —
`OpensPanel`, que ya existía y que el banco devuelve `true` — en vez de por el
componente. Quien se abre, se abre con E, y un dron o una terminal nuevos
entran sin tocar al personaje.

## El arrastre pedía dos clics, y la causa estaba en el delegado

Reportado como que «a veces hay que dar dos clics para poder arrastrar». No era
Slate ni el umbral de 2 px: era que **marcar repintaba la rejilla entera**.

`SetMarkedSlot` emitía `OnInventoryUpdated`, el menú respondía con
`ClearChildren` y rehacía las cuarenta celdas — y eso **destruía la celda que
tenías bajo el ratón** justo después de que pidiera el arrastre. Slate perdía
al widget a medio gesto, así que el primer clic solo marcaba.

`UInventoryComponent` tiene ahora **`OnMarkedSlotChanged(int32)`**, un delegado
propio, y `SetMarkedSlot` y `ClearMarkedSlot` emiten ese en vez del de
inventario. En el menú, `AlMarcar` recorre los hijos que **ya existen** y les
cambia el borde; no crea ni destruye nada.

| | Antes | Ahora |
|---|---|---|
| Qué emite marcar | `OnInventoryUpdated` | **`OnMarkedSlotChanged`** |
| Qué hace el menú | `ClearChildren` + 40 celdas nuevas | recorre los hijos y repinta el borde |
| La celda bajo el ratón | se destruye | **sobrevive** |

**Cada rejilla se compara con la marca de SU inventario.** Con una sola,
marcar en el cofre encendería también la misma casilla de la mochila: son dos
componentes distintos y cada uno lleva su `MarkedSlot`.

**La ficha del ítem se saca aparte, sin rehacer la rejilla.** `FichaMarcada`
lee la casilla marcada del cofre primero y la de la mochila después — el mismo
orden que `TraspasarMarcada`, para que lo marcado en el cofre mande igual que
con F. Antes la ficha se rellenaba **dentro** del bucle que construía las
celdas, así que dependía del repintado que acabamos de quitar.

## Agacharse con C, fabricar a mano con Q

A petición del usuario. `IA_Craft` pasa de **C** a **Q** y la **C** queda libre
para `IA_Crouch`, una acción nueva.

**El agachado es un estado, no un mantener.** Con `Started` y un toggle, una
pulsación entra y otra sale; mantener la tecla obligaría a tenerla pulsada para
moverse agachado, que es justo lo que cansa.

No hubo que tocar la máquina de estados: `ABP_Astronaut` ya tiene `CrouchIdle`
colgando de `bIsCrouching`, que lee `bIsCrouched` del `Character`.

**Sin `bCanCrouch`, `Crouch()` no hace absolutamente nada y no avisa.** Es el
fallo mudo clásico del agachado: la propiedad vive en `NavAgentProps` del
`CharacterMovementComponent` y nace en falso. Puesta en los dos Blueprints de
personaje.

| Comprobado en PIE | Resultado |
|---|---|
| Llamar al evento de `IA_Crouch` | `is_crouched` **true** |
| Llamarlo otra vez | `is_crouched` **false** |
| Velocidad agachado | 150 |

## El zoom de sprint estaba escrito y no lo llamaba nadie

`UAimCameraComponent::SetSprinting` existía desde la tanda anterior y
**ninguna parte del proyecto la llamaba**, así que correr no movía la cámara
por mucho que los valores estuvieran puestos. Ahora la llama el `Started` de
`IA_Sprint`, y el `Completed` la apaga **sin condición**: si sueltas la tecla
en el aire, al caer no puedes quedarte ni corriendo a 450 ni con la cámara
pegada.

Y los dos bonos iban **al revés**: eran +45 de brazo y +7 de FOV, o sea la
cámara se alejaba al correr. Correr quiere acercarse.

| | Antes | Ahora |
|---|---|---|
| `SprintArmBonus` | +45 | **−62** |
| `SprintFovBonus` | +7 | **+6** |

| Medido en PIE | Brazo de cámara |
|---|---|
| Reposo | 460,0 |
| Corriendo | **398,0** |
| Al soltar | 460,0 |

## El jetpack: el segundo espacio no es un doble salto

La mochila propulsada ya hacía el dash; faltaba la otra mitad. El **segundo
espacio, ya en el aire**, enciende el propulsor: mantenerlo sube mientras quede
combustible y soltarlo lo apaga. Mantener es lo que distingue un jetpack de un
impulso, y por eso no es un doble salto.

`UJetpackDashComponent` gana `TryJetpack`, `StopJetpack`, `IsJetpackActive` y
`GetJetpackFraction`. El empuje va por **temporizador repetido**, no por Tick:
cada paso suma `JetpackAccel × JetpackPaso` a la vertical y la recorta a
`JetpackMaxClimb`, que es lo que evita que la velocidad se dispare.

| Propiedad | Valor |
|---|---|
| `JetpackAccel` | 1150 |
| `JetpackMaxClimb` | 330 |
| `JetpackSeconds` | 0,9 |
| `JetpackCooldown` | 2,0 |
| `JetpackPaso` | 0,02 |

**`AlAterrizar` apaga el propulsor y rellena el depósito.** Es el mismo sitio
que ya reiniciaba la cuenta de esquivas, y por lo mismo: aterrizar es el evento
que devuelve la mochila a cero.

**El `Completed` de `IA_Jump` apaga sin condición**, igual que el sprint:
soltar tiene que apagar el propulsor aunque para entonces ya hayas tocado
suelo.

## El dash: sin destello, y distinto según hacia dónde

«Hay un efecto raro azul o destello que se ve mal». Era una `UPointLightComponent`
cian a la espalda, puesta como aviso del dash. **Quitada entera** — no atenuada:
un punto de luz azul sobre el traje blanco no se lee como propulsión, se lee
como un fallo.

El dash gana además dirección. `EDashDirection` (Adelante, Atrás, Izquierda,
Derecha) se calcula contra la rotación **del control**, no la del actor, porque
es hacia donde mira el jugador lo que define «a la izquierda».

| Sentido | Escala |
|---|---|
| Adelante | **0,75** |
| Izquierda / derecha | **1,15** |
| Atrás | **1,25** |

Hacia los lados y atrás es donde una esquiva sirve; hacia delante es casi una
carrera, así que se recorta. `OnDashed` pasa a dos parámetros —el vector y el
sentido— para que la animación pueda elegir clip.

## Lo que esta tanda deja abierto

- **El jetpack no se ha medido en vuelo.** El código está compilado y cableado,
  pero la medición falló por la trampa de siempre: `MOVE_FALLING` escrito a mano
  no es estar cayendo hasta el siguiente fotograma, y un salto de verdad no
  cabía en los 25 s que PIE aguanta por llamada. Falta la tabla de alturas.
- **No hay barra de enfriado del dash ni de combustible del jetpack en el HUD.**
  `GetDashCooldownFraction` y `GetJetpackFraction` están y no los pinta nadie.
- **No hay animación de dash hacia delante.** `EDashDirection` llega al
  Blueprint y nadie la usa todavía.
- **El arrastre a la primera no se ha probado con ratón de verdad.** La sesión
  es remota: el clic en segundo plano se rechaza y la captura de pantalla
  completa devuelve 0×0. Lo que sí está comprobado es que marcar ya no dispara
  ningún `ClearChildren`, que era la causa.

## Locomoción direccional: andar de lado y hacia atrás

Con el arma fuera el cuerpo queda clavado a la cámara, así que andar a la
izquierda deja de ser andar: es desplazarse de lado. Con el ciclo de andar de
frente puesto, el personaje patinaba en diagonal.

`A_Astronaut_StrafeL`, `_StrafeR` y `_WalkBack` (1,333 s, el mismo ciclo que
`A_Walk`) salen de `Art/Scripts/locomocion_direccional.py`. **No se animan de
cero: salen de `A_Walk` escalando y desfasando sus curvas**, que es lo que el
proyecto ya hizo con `A_Sprint`. Así el ritmo y el cierre del ciclo se
conservan por construcción.

- **De lado**: la zancada fore-aft se recorta al 35 % y aparece una apertura
  lateral — un seno en oposición entre las dos piernas, que es literalmente lo
  que es un paso lateral. El torso se inclina hacia donde vas.
- **Hacia atrás**: no es andar al revés reproducido, es el mismo ritmo con la
  pierna alcanzando por **detrás**. Eso es negar el balanceo alrededor de su
  media, lo que deja el doblez de rodilla intacto — una rodilla siempre dobla
  hacia el mismo lado. El torso se echa atrás.

### Los ejes se midieron otra vez, y menos mal

Rotando el muslo 25° en cada eje y viendo adónde va la rodilla:

| Eje de `thigh_l` | La rodilla se mueve (cm) |
|---|---|
| X | (−0,2, **−19,3**, 5,2) → hacia delante: es la **flexión** |
| Y | (0, 0, 0) → el eje longitudinal, no mueve nada |
| Z | (**+19,3**, 0,2, 4,9) → lateral: es la **abducción** |

Confirma lo que ya estaba escrito para la flexión y añade la abducción, que no
lo estaba.

### El bug que no dio error: el desplazamiento se sumaba 32 veces

`A_WalkBack` salió con **128° de desajuste** entre el último fotograma y el
primero, o sea un tirón en cada vuelta. La causa:

```python
fc = cb.fcurves.find(dp, index=0) or cb.fcurves.new(dp, index=0)
for f in range(ini, fin + 1):
    v = fc.evaluate(f)           # <-- lee la clave que se acaba de escribir
    fc.keyframe_points.insert(f, v + offset)
```

`fc.evaluate(f)` sobre una curva **que se está construyendo** devuelve la
última clave escrita, así que el desplazamiento se acumula: 32 × 4° = 128°.
Se arregla tomando una foto de los valores **antes** de escribir nada.

`A_StrafeL` no lo sufrió por casualidad —su curva se sembraba antes con un
seno de amplitud cero—, que es justo lo que hace peligroso este fallo: aparece
en una de tres y parece aleatorio.

Comprobado en los tres: **0,000° de desajuste** entre el fotograma 33 y el 1.

**Y ojo con la clave de cierre.** `A_Walk` ya cierra en el 33 desde la tanda
del ciclo de carrera; añadir otra en el 34 sostendría la pose dos fotogramas
en cada vuelta, que es exactamente el fallo que tuvo `A_JumpLoop`.

### Quién elige el estado

`Direccion` es el ángulo entre hacia dónde mira el cuerpo y hacia dónde anda,
de −180 a 180, escrito cada fotograma con **`CalculateDirection`** del motor.
Calcularlo a mano con dos productos escalares y un `atan2` es pedir un signo
cambiado, y en este proyecto eso ya costó una tanda entera con el braceo.

| `Direccion` | Estado |
|---|---|
| \|d\| < 45 | `Moving` (el BlendSpace de siempre) |
| 55 … 130 | `StrafeR` |
| −55 … −130 | `StrafeL` |
| \|d\| > 130 | `MovingBack` |

Los umbrales de entrada y de salida **no son los mismos** (55 para entrar, 45
para salir): sin esa histéresis, una dirección que oscile alrededor del umbral
hace entrar y salir del estado continuamente, que es el mismo parpadeo por el
que andar y correr se juntaron en un BlendSpace.

`Sprint` se cierra a `|Direccion| < 50`: correr de lado con el clip de correr
de frente no tiene sentido, así que cae a `Moving` y de ahí al strafe.

| Medido en PIE a 300 cm/s | `Direccion` |
|---|---|
| Andando a la derecha | **90,0** |
| Andando a la izquierda | **−90,0** |
| Andando hacia atrás | **−180,0** |

## Mantener para abrir, como en Fortnite

Una pulsación suelta abría el cofre al pasar por encima sin querer. Ahora
`UInteractorComponent` tiene `StartHold` / `CancelHold` / `GetHoldProgress`, y
la **E** mantiene medio segundo sobre lo que abre panel.

**Sólo los que abren panel piden mantener.** Se pregunta por
`IInteractableInterface::OpensPanel`, no por la clase, así que un dron o una
terminal nuevos entran sin tocar nada. Un montón del suelo se sigue cogiendo
al pulsar: mantener medio segundo por cada objeto que recoges sería un
castigo, mientras que abrir un cofre sin querer sí molesta.

El aro va por **temporizador repetido a 30 Hz**, no por Tick. Dos guardas que
importan:

- **Si el objetivo cambia o se va mientras mantienes, el aro se cae.**
  Completar sobre otra cosa de la que empezaste sería una sorpresa.
- **Primero se apaga el aro y después se interactúa.** Abrir el panel emite
  eventos de UI, y el aro tiene que estar ya fuera cuando lleguen.

El `Completed` de la tecla cancela **sin condición**: si sueltas con el panel
ya abierto no hay aro que cancelar y no pasa nada, pero dejarlo fuera dejaría
el aro pegado en pantalla si el objetivo desaparece mientras mantienes.

El aro se pinta con `M_UI_Reloj` centrado bajo la mira — donde lo pone
Fortnite, porque se mira al cofre y no al HUD.

| Comprobado en PIE | Resultado |
|---|---|
| Objetivo delante | `BP_StorageContainer_C_2` |
| `StartHold` | devuelve **false**: no resuelve al pulsar, empieza a mantener |
| `IsHolding` justo después | **cierto** |
| Al acabar | deja de mantener y **el cofre se abre** (ratón libre, panel en pantalla) |

**Y una trampa de medida que ya había mordido antes**: `GetBestInteractable`
usa `GetActorEyesViewPoint`, que en un peón poseído devuelve la rotación del
**controlador**. Girar el actor no basta — el primer intento no encontró
ningún objetivo estando pegado al cofre. Hay que usar `SetControlRotation`.

## El reloj del enemigo, y dos barras más en el HUD

**La barra de sospecha del enemigo era recta, y una barra recta no dice «te
está localizando».** Lo que hay que comunicar es tiempo, y eso lo dice un
círculo llenándose. `M_UI_Reloj` es un material de interfaz que lo pinta con
un parámetro `Fraccion`, así que el llenado es continuo y no por pasos:

- El ángulo sale de `Arctangent2` sobre el UV centrado, normalizado a 0..1.
- Es una **corona, no un disco**: un disco lleno taparía al enemigo.
- El color interpola de ámbar a rojo con la propia fracción.

Con el aro lleno el reloj **se oculta**: el `!` ya lo dice, y dejarlo puesto
sería un círculo fijo sobre cada enemigo durante todo el combate.

El MID se pide con `Image.GetDynamicMaterial` y no se guarda en ninguna
variable: el propio `UImage` lo crea una vez y lo cachea.

Y en el HUD, bajo la barra de vida, dos barras finas de 7 px: **`BarraDash`**
(ámbar, el enfriado de la esquiva) y **`BarraJet`** (cian, el combustible).
Van ahí y no en una esquina propia porque son del personaje, como la vida: el
jugador ya mira ese rincón.

**Hace falta un `SizeBox` por barra.** Un `ProgressBar` no tiene altura
propia: la saca del estilo, y sin eso saldrían igual de gruesas que la de
vida.

Las dos se mueven en el Tick del HUD, no por delegado, y es a propósito: el
enfriado y el depósito **bajan de forma continua**, así que un evento sólo
avisaría al empezar y al acabar y se verían saltar de vacío a lleno. Es el
mismo criterio que el medidor de calor.

## Los objetos del suelo, homologados

Iban de 24 a 75 cm: un lingote al lado de un vial rompía la lectura. No se
igualan —un lingote SÍ tiene que verse mayor que un vial— sino que se
**comprime el rango con una potencia**:

```
tamaño_final = 26 · (lado / 26) ^ 0,35
```

| | Antes | Ahora |
|---|---|---|
| Menor / mayor en el suelo | 23,9 / **75,2 cm** | 21,5 / **37,7 cm** |
| Veces de diferencia | **3,1×** | **1,8×** |
| Carabina Krahe | 75,2 cm | **37,7 cm** |

Las armas bajan de verdad —la carabina a la mitad— y siguen siendo las piezas
mayores, que es lo que se pedía.

## Cinco trampas nuevas de la API de Python

| Lo que NO funciona | Qué hacer |
|---|---|
| `wbe.get_widgets(bp)` como lista | es un `UMGWidgetTreeInfo`: el array es `.widgets`, y cada entrada tiene `.widget`, `.widget_name` y `.parent` |
| `wbe.create_and_add_widget(...)` como widget | devuelve la **ficha**, no el widget: hay que coger `.widget` o todo lo que se le escriba falla con «Failed to find property» |
| `EdGraphPinType.set_editor_property('pin_category', …)` | no se escribe: copiar el tipo de una variable que ya exista con `get_member_variable_type` |
| `BEL.add_member_variable(bp, nombre, tipo, valor)` | sólo acepta **tres** argumentos |
| `AnimBlueprint.new_variables` | no está expuesta: comprobar la variable leyéndola del CDO |

Y una vieja que vuelve a morder: **el `<` y el `>` del DSL llegan escapados
como `&lt;` y `&gt;` en el resultado de `Read`**. Si se copian tal cual al
`oldString` de un `Edit`, el ancla no se encuentra — y el fallo invalida la
sesión de lectura, así que hay que releer antes de reintentar.

## Lo que esta tanda deja abierto

- **El aro a medio llenar no se ha visto.** Que empieza a mantener y que al
  acabar el cofre se abre está medido; los valores intermedios salieron en 0
  porque el editor en segundo plano tickea mucho más despacio que el
  temporizador del juego, así que las muestras cayeron ya terminadas.
- **`A_Dash` y `A_Reload` están importadas y no las reproduce nadie.** Hacen
  falta dos llamadas a `PlaySlotAnimationAsDynamicMontage` — `A_Dash` a cuerpo
  entero desde `OnDashed`, `A_Reload` en el slot `UpperBody` desde
  `OnReloadChanged`. Los clips cierran a delta cero, así que entran y salen
  sin salto.
- **No hay clip de dash por sentido.** `EDashDirection` llega al Blueprint y
  `A_Dash` es uno solo.
- **Las tres nuevas de locomoción no se han jugado.** `Direccion` da 90, −90 y
  −180 exactos y las transiciones están escritas, pero nadie ha andado de lado
  con el teclado para ver si el pie patina.
- **La mochila sigue sin ser una pieza aparte.** Los propulsores visibles que
  pediste piden separarla de la malla del cuerpo en Blender, como el casco.
- **El panel de stats de armas sigue sin existir como ventana.** `FWeaponStats`,
  `GetStatsOfClass` y `ApplyStatsToClass` están en C++ y listos; falta el
  Editor Utility Widget que los llame.
