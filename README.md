# Space Mount

Acción-RPG en tercera persona. Exploración del sistema solar, año 2035.
**Unreal Engine 5.9** · módulo de juego `SpaceMount` · proyecto `PrototipAI.uproject`.

> **Fase 1 — Greybox.** Solo funcionalidad core en `L_TestSandbox`.
> Las reglas de arquitectura y el estado real de cada sistema están en
> [`CLAUDE.md`](CLAUDE.md). Ese fichero manda: léelo antes de tocar nada.

---

## Clonar el proyecto

El repositorio usa **Git LFS** para los binarios (`.uasset`, `.umap`, `.blend`,
`.fbx`, texturas). Sin LFS te bajas punteros de texto en vez de los assets y el
editor abre el proyecto roto.

```bash
git lfs install            # una sola vez por máquina
git clone https://github.com/DANSTOOK/SPACE-MOUNT.git
cd SPACE-MOUNT
git lfs pull               # por si el clone no trajo los binarios
```

## Qué necesitas instalado

| Pieza | Versión | Para qué |
|---|---|---|
| Unreal Engine | **5.9** | el proyecto no abre en versiones anteriores |
| Visual Studio 2022 | con *Desarrollo de juegos con C++* | compilar el módulo `SpaceMount` |
| Git LFS | 3.x | bajar los assets |
| Blender | 5.3 | solo si vas a tocar `Art/Working/` |

## Primera vez

1. Clic derecho en `PrototipAI.uproject` → **Generate Visual Studio project files**.
2. Compila `SpaceMountEditor | Win64 | Development`.
3. Abre `PrototipAI.uproject` y carga `Content/SpaceMount/Maps/L_TestSandbox`.

Compilar sin abrir Visual Studio, **con el editor cerrado** (Live Coding bloquea
a UnrealBuildTool):

```
"<UE>/Engine/Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe" \
  "<UE>/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll" \
  SpaceMountEditor Win64 Development -Project="<ruta>/PrototipAI.uproject"
```

---

## Qué hay en cada carpeta

```
Source/SpaceMount/      C++: arquitectura core, componentes, data assets
  Core/                 GameMode, interfaces, gravedad por cuerpo celeste
  Systems/Inventory/    inventario, pickups, catálogo de ítems
  Systems/Combat/       (vacío — Bloque 2)
  Systems/Crafting/     (vacío — Bloque 3)

Content/SpaceMount/     assets del juego
  Maps/                 L_TestSandbox
  UI/                   widgets del inventario
  Systems/Inventory/    DA_Helio3, DA_Chatarra, DA_Moscovio115, DA_PistolaLaser
  Contenido planetas pruebas/
                        skybox SKYGALAXY (6 caras .exr) y texturas 8K
                        de los 8 planetas

Art/                    fuera de Content/ para que Unreal no lo indexe
  Source/               descargas y exports originales, intactos
  Working/              .blend de trabajo
  Previews/             renders de referencia

docs/VERSIONADO.md      cómo versionar, volver atrás y trabajar en paralelo
CHANGELOG.md            qué cambió en cada versión y por qué
```

## Lo que NO está en el repositorio

`Binaries/`, `Intermediate/`, `DerivedDataCache/`, `Saved/` y los proyectos de
Visual Studio: los regenera el motor. Si te faltan, compila y abre el editor.

`Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini` tampoco está, y ahí
vive `bAutoStartServer=True` del plugin `ModelContextProtocol`. Es un ajuste por
usuario: si quieres pilotar el editor por MCP, ponlo tú en tu máquina.

---

## Antes de hacer commit

Lee **[`docs/VERSIONADO.md`](docs/VERSIONADO.md)**. Lo esencial:

- Los `.uasset` y `.umap` son **binarios y no se pueden fusionar**. Dos personas
  no tocan el mismo asset a la vez. Usa `git lfs lock` para avisar.
- Trabaja en una rama (`feat/...`, `fix/...`), nunca directo sobre `main`.
- Cada versión lleva etiqueta y entrada en el `CHANGELOG.md`.
