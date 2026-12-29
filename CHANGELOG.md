# Changelog

Qué cambió en cada versión de Space Mount y **por qué**. Formato basado en
[Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/); numeración
`MAYOR.MENOR.PARCHE` según [`docs/VERSIONADO.md`](docs/VERSIONADO.md).

Para volver a cualquier versión etiquetada, mira la sección *Rollback* de esa guía.

---

## [Sin publicar]

### Añadido
- **Nueve pickups nuevos en `L_TestSandbox`**, uno por cada familia del catálogo:
  regolito x12, hielo de agua x7, placa de circuito x3, celda de energía x5,
  cartucho de oxígeno x2, kit de parches x4, multiherramienta, cortador de plasma
  y núcleo de datos. Las tres herramientas y el artefacto son `bUnique`, así que
  sirven para comprobar en el mapa que de un arma solo entra una.
- **Materiales por tipo de objeto** (`MI_Pickup_Recurso`, `_Consumible`,
  `_Herramienta`, `_Artefacto`): el suelo del sandbox se lee de un vistazo sin
  tener que acercarse a leer el aviso.

### Añadido (cofres, descarte y barra rápida, verificado en PIE)
- **Cofres y cajas con inventario propio** (`AStorageContainerBase`). Un actor con
  su propio `UInventoryComponent`: el mismo componente que lleva el jugador, con
  las mismas reglas de apilado, en vez de un inventario de cofre aparte que pudiera
  divergir. El cofre no abre la UI: emite `BP_OnOpened` y el Blueprint decide.
  `BP_StorageContainer` busca el menú por clase, no casteando al personaje, así que
  el cofre no sabe quién lo abre.
- **`FContainerLootEntry` y tabla de loot**: ítem, cantidad mínima y máxima y
  probabilidad. Con `LootSeed` fijo un cofre da siempre lo mismo; con 0, cambia.
  Tres cajas en `L_TestSandbox` con semillas 1101, 2077 y 0.
- **`TransferSlotTo` y `TransferAllTo`** en `UInventoryComponent`. Preguntan antes
  de quitar: si en la mochila solo caben 3 de 10, se mueven 3 y los otros 7 se
  quedan en el cofre. Nada desaparece por el camino. Probado en los dos sentidos:
  Helio-3 x7 del cofre a la mochila y regolito x15 de la mochila al cofre.
- **Un solo widget de casilla para los dos inventarios.** `InvPropio` vacío es la
  mochila del peón, relleno es el cofre abierto; `OnDrop` llama a `MoveSlot` si
  origen y destino son el mismo inventario y a `TransferSlotTo` si son distintos.
- **Casilla TIRAR y soltar fuera del menú.** `DropSlotToWorld` vacía la casilla y
  deja un `BP_Pickup_Base` delante del jugador, recogible otra vez: tirar no borra.
  Si el actor no llega a generarse, la casilla no se toca. Probado: arrastrar a
  TIRAR subió los pickups del mapa de 21 a 22, y soltar fuera del panel de 22 a 23.
- **Barra rápida de 9 ranuras**, como la imagen de referencia. Son las primeras 9
  casillas del propio inventario, no un array aparte: así arrastrar un objeto a la
  barra es un `MoveSlot` normal y no hay dos sitios donde pueda estar la misma
  pistola. `CycleHotbarSlot` corrige el signo del módulo, porque en C++ `-1 % 9`
  da `-1` y no `8`. Siempre visible, dentro y fuera del menú.
- **Teclas 1-9 y rueda del ratón** para elegir ranura. Las nueve teclas comparten
  una sola acción `IA_HotbarSlot` (Axis1D) con un modificador `Scalar` por dígito,
  en vez de nueve acciones y nueve eventos para lo mismo. En la barra el clic
  izquierdo elige en lugar de arrastrar, también sobre una ranura vacía.

### Añadido (arrastrar y soltar, verificado en PIE)
- **Arrastrar casillas con el ratón.** La carga útil es la casilla de origen; el
  destino lee su `MiIndice` y llama a `MoveSlot`, que ya sabía fusionar,
  intercambiar y rechazar. Bajo el ratón viaja un clon de la casilla como
  fantasma. Probado con arrastres reales: mover a hueco vacío, fusionar 10 sobre
  14 en una sola casilla de 24, e intercambiar dos ítems distintos.
- **Partir pilas con el botón derecho**, por la mitad (`SplitSlot`). Repetir baja
  40-20-10-5-2-1 y da cualquier cantidad sin teclear un número. 24 → 12 y 12.

### Corregido
- **Las casillas no recibían nada del ratón.** El `UserWidget` de
  `WBP_InventorySlot` estaba en `SelfHitTestInvisible`, así que sus eventos de
  ratón no se disparaban nunca y el clic se iba al visor del juego. Puesto a
  `Visible`.
- **El arrastre no arrancaba.** El pin `DragKey` de `DetectDragIfPressed` nace
  vacío cuando el nodo se crea por código (en el editor aparece con el botón
  izquierdo ya puesto). Escrito `"LeftMouseButton"` a mano.
- **Los nombres se cortaban por los dos lados** y el `[E] cerrar` quedaba fuera
  del panel. Letra de 8, texto que se parte en dos líneas, panel de 980x420 y
  celdas que se estiran hasta llenar su hueco, así que las vacías miden igual
  que las ocupadas.
- **El teclado no era el que decía la documentación.** `IA_Interact` estaba en
  **E** y no en F, y `IA_Inventory` **no tenía ninguna tecla**: el menú no se
  podía abrir con el teclado y el aviso "[F]" de la pantalla mentía. Ahora F
  recoge y E abre la mochila, probado en PIE con pulsaciones de verdad.
- **En UE 5.9 las teclas viven en `IMC_Default.DefaultKeyMappings`**, no en el
  array `Mappings` heredado, que el editor ya no lee. Escribir en el array
  equivocado no da error y simplemente no ata nada.
- **El editor no estaba guardando los assets rastreados.** El atributo `lockable`
  de `.gitattributes` los deja en solo lectura, y Unreal **no avisa**: dice que
  guardó, el paquete sigue sucio en memoria y al cerrar se pierde. Los cofres,
  la barra y el menú funcionaban en PIE sin estar en disco. Quitado `lockable`
  de `.uasset`, `.umap` y `.blend`; el bloqueo pasa a ser acuerdo humano hasta
  que se active el plugin de Git de Unreal. Explicado en `docs/VERSIONADO.md`.

### En curso
- Nada pendiente de la mochila. Lo siguiente es el Bloque 2.

### Pendiente
- Crear `DA_Luna` y enchufar la gravedad al GameMode, para borrar el
  `GlobalGravityZ = -162` escrito a mano en `L_TestSandbox`.
- Bloque 2: armas láser, `UHealthComponent`, tipos de daño.
- Bloque 3: crafteo.

---

## [0.3.0] — 2026-12-29

Primera versión en Git. El repositorio arranca aquí: **todo lo anterior está
descrito más abajo pero no se puede recuperar con `git`**, porque se hizo antes
de que el proyecto estuviera versionado.

### Añadido
- **Objetos únicos (`bUnique`).** Armas y herramientas de las que solo cabe
  **una en toda la mochila**, no una por casilla: se recoge una pistola láser, no
  cinco. `AddItem` y `GetAcceptableAmount` aplican la regla juntos, para que lo
  que el pickup deja coger y lo que el inventario acepta de verdad no se
  contradigan nunca.
  Comprobado: añadir 5 pistolas mete 1; el segundo intento mete 0, y
  `GetAcceptableAmount` devuelve 0 aunque queden 39 casillas libres.
- **`MoveSlot(origen, destino)`** — lo que hará arrastrar una casilla sobre otra.
  Mismo ítem: apila lo que quepa y deja el sobrante en origen. Distinto ítem o
  destino vacío: las intercambia. Destino ya lleno: no hace nada, porque
  intercambiarlas sorprendería al jugador.
  Comprobado: 18+12 del mismo ítem fusionan a 30; casillas 0 y 7 con ítems
  distintos se intercambian.
- **`SplitSlot(casilla, cantidad)`** — parte una pila y manda el trozo a la
  primera casilla vacía. Partir la pila entera devuelve `INDEX_NONE` a propósito:
  dejaría una casilla vacía y otra idéntica, que no es partir nada.
  Comprobado: 30 de Helio-3 → 18 y 12; partir los 18 enteros no hace nada.
- **`TakeFromSlot(casilla, cantidad, OutRemoved)`** — saca unidades sin vaciar la
  casilla. Es lo que necesita "soltar 5 de 40".
  Comprobado: sacar 7 de 30 deja 23.
- **`DA_PistolaLaser`** — arma de prueba (`MaxStack 1`, `bUnique`, 2,5 kg) para
  ejercer la regla de objeto único. Solo el dato: el arma no dispara todavía.
- **Rejilla de casillas en la UI.** `WBP_InventoryTest` pinta 8 columnas con una
  celda por casilla real, ocupada o no. Cada celda es un `WBP_InventorySlot` que
  sabe pintarse sola. La UI sigue sin conocer el catálogo: recorre `GetSlots()`.
- **`UCelestialBodyDataAsset` y `ASpaceMountGameModeBase`** compilados y visibles
  en el editor. La gravedad deja de ser una constante suelta y pasa a ser una
  propiedad del cuerpo celeste, leída una vez al arrancar.
- Control de versiones: `.gitignore`, `.gitattributes` con Git LFS, `README.md`,
  `docs/VERSIONADO.md` y este changelog.

### Cambiado
- **`MaxStack` por defecto: 1 → 40**, y **`NumSlots` por defecto: 24 → 40.**
  Antes las 40 casillas iban puestas a mano en la plantilla del componente del
  personaje; ahora salen del C++ y cualquier inventario nuevo nace bien.
- **El toggle del menú dispara con `Started`, no con `Triggered`.** `Triggered` se
  repite cada fotograma mientras la tecla está bajada: una pulsación daba unos 10
  cambios de estado y el menú parecía parpadear.
- **Controles separados: `F` interactúa, `E` abre la mochila.** Antes `E` hacía
  las dos cosas.
- **Salto lunar de 350 a 175 cm/s.** Con 1,62 m/s² el impulso de la Tierra
  mandaba al personaje a 3,78 m de altura; ahora el ápice es 0,95 m, que se puede
  jugar.

### Corregido
- **`UCharacterMovementComponent::PhysicsVolume` no existe** y rompía la
  compilación. El volumen de física es del mundo, no del componente: se pide con
  `GetPhysicsVolume()`.
- **Los pickups no tenían malla.** `static_mesh` estaba vacío en el CDO *y* en
  cada instancia ya colocada en el mapa: las instancias no heredan un cambio
  posterior del CDO, así que hubo que ponerla en las dos partes.
- **El aviso de recoger decía `[E]` cuando la tecla ya era `F`.** El texto va
  escrito a mano en el widget y no se lee del `IMC_Default`.
- **Las teclas no respondían.** UE 5.9 guarda las asignaciones en
  `default_key_mappings.mappings`, no en el array `mappings` de primer nivel.

### Añadido (arte y contenido)
- **Skybox `SKYGALAXY`** — cubemap de 6 caras `.exr` con su material
  (`SpaceSB_MAT`), en `Content/SpaceMount/Contenido planetas pruebas/skybox/`.
  Es el cielo del proyecto en general.
- **Texturas 8K de los 8 planetas** (Mercurio, Venus, Tierra, Marte, Júpiter,
  Saturno, Urano, Neptuno) y un `asset_planeta`, para los fondos de los capítulos.
- **Astronauta base** en `Art/Working/CH_Astronaut.blend` con sus texturas, y el
  export original de Meshy intacto en `Art/Source/`.

---

## Antes de Git — historia del greybox

Estas tres etapas pasaron antes de que el proyecto estuviera versionado. Se
documentan porque explican por qué el código está como está, pero **no hay
etiquetas a las que volver**: el historial recuperable empieza en `0.3.0`.

### Etapa 3 — La mochila (diciembre 2026)
Menú de inventario en una ventana aparte, 40 casillas, peso informativo,
liberación del ratón al abrir. Efecto lateral que conviene recordar: con el ratón
libre el visor de PIE pierde el foco, así que el comando `shot` captura el visor
del editor en vez de la partida.

### Etapa 2 — Gravedad por cuerpo celeste
El juego salta entre Luna, Marte y Fobos, y la gravedad cambia el salto, el
jetpack, la caída y el alcance al lanzar. Por eso **no** se escribe en el
`WorldSettings` de cada mapa: ahí nadie puede consultarla en ejecución. Se decidió
que `GravityScale` del `CharacterMovementComponent` se queda en 1.0 — la gravedad
real vive en `WorldSettings`, y tocar las dos multiplicaría el efecto.
De momento solo la Luna (1,62 m/s²), por decisión de alcance.

### Etapa 1 — Inventario y loot (Bloque 1)
Conversión del proyecto de solo-Blueprints a C++ (módulo `SpaceMount`),
`IInteractableInterface`, `UInteractorComponent`, `EItemType`, `FInventorySlot`,
`UItemDataAsset`, `UInventoryComponent` y `APickupActorBase`.

Decisión de arquitectura: **componentes C++ estándar, no GAS.** GAS aporta
replicación de atributos, predicción de cliente y efectos apilables, y nada de eso
hace falta en un sandbox de un jugador; su coste de arranque frena el greybox. La
reevaluación toca en el Capítulo 2, con los poderes psíquicos del *Proyecto
Valkiria*. Para que migrar no sea reescribir: el daño pasará siempre por
`UHealthComponent`, los tipos de daño son clases `UDamageType`, y nada de lógica
de combate en los Blueprints de personaje.

Para cumplir la prohibición de `Tick`, el pickup **se registra a sí mismo** en el
interactor desde sus propios eventos de overlap, en vez de que nadie sondee cada
fotograma.

Verificado en PIE con números: apilado 3+5 → 8 en una casilla; reparto 128 de
Helio-3 → 40/40/40/8; peso 128×0,5 + 6×1,2 + 1×3,0 = 74,2 kg exactos; inventario
lleno 24/24 → `IsFull` cierto; recogida parcial con hueco para 1 y montón de 2 →
coge 1 y el pickup sobrevive con 1; sin hueco → coge 0 y el pickup no se destruye.

---

[Sin publicar]: https://github.com/DANSTOOK/SPACE-MOUNT/compare/v0.3.0...HEAD
[0.3.0]: https://github.com/DANSTOOK/SPACE-MOUNT/releases/tag/v0.3.0
