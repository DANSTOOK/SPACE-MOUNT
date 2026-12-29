# Versionado, rollback y trabajo en paralelo

Cómo se guarda, se explica y se deshace cada cambio de Space Mount.

---

## 1. El problema que hay que respetar: los assets son binarios

Un `.cpp` lo fusiona Git solo: dos personas pueden editar el mismo fichero en
sitios distintos y Git junta los dos. Un `.uasset` **no**. Es un binario opaco;
si dos personas lo cambian a la vez, Git no puede mezclarlos y alguien pierde su
trabajo entero.

De ahí salen dos reglas que no se negocian, y están abajo.

### Bloquear un asset

**`lockable` está quitado a propósito, y no conviene devolverlo sin más.** Ese
atributo deja los ficheros rastreados en **solo lectura** al clonar, y Unreal
**no avisa cuando no puede guardar**: el editor dice que guardó, el asset sigue
sucio en memoria y al cerrar se pierde todo. Aquí costó un buen rato de trabajo
antes de notarlo, con el cofre y la barra rápida funcionando en PIE pero sin
escribirse a disco.

Si en el futuro se quiere bloqueo real, la forma correcta no es el atributo a
secas: es activar el **plugin de Git de Unreal** (Revision Control dentro del
editor), que pide el lock antes de dejarte editar y deja el fichero escribible.
Hasta entonces, el acuerdo es humano:

1. **Un asset, una persona a la vez.** Avisa antes de tocar un `.uasset` o un
   `.umap` que ya esté en `main`.
2. **Rama por tarea.** `main` siempre compila y siempre abre.

Si aun así quieres bloquear uno suelto, LFS lo permite sin el atributo:

```bash
git lfs lock   "Content/SpaceMount/UI/WBP_InventoryTest.uasset"
git lfs locks                     # ver quién tiene qué bloqueado
git lfs unlock "Content/SpaceMount/UI/WBP_InventoryTest.uasset"
```

**Si el editor no guarda, mira primero los permisos:**

```bash
find Content \( -name '*.uasset' -o -name '*.umap' \) ! -writable
```

Si sale algo, `chmod u+w` sobre esa lista y vuelve a guardar en el editor antes
de cerrarlo.

Si alguien te bloqueó un asset que necesitas, háblalo. No lo fuerces.

### Tres formas distintas de que un guardado falle en silencio

Van ya tres, todas descubiertas perdiendo trabajo. Ninguna da error; en las tres
el editor se queda tan tranquilo y el `.uasset` en disco sigue siendo el viejo.

| Qué pasa | Cómo se nota | Salida |
|---|---|---|
| **1. Ficheros en solo lectura** por el atributo `lockable` | El asset sigue sucio tras guardar | Quitar `lockable`; `chmod u+w` sobre la lista de arriba |
| **2. `EditorAssetLibrary.save_asset` devuelve `False`** sin decir por qué, con el fichero escribible y sin locks | `get_dirty_content_packages()` sigue listándolo | `EditorLoadingAndSavingUtils.save_packages([pkgs], True)` |
| **3. El paquete nunca se marca como sucio** | `get_dirty_content_packages()` dice `[]` y el fichero en disco es antiguo | `save_asset(ruta, only_if_is_dirty=False)` |

La tercera es la más traicionera porque **el proyecto parece limpio**. Pasa al
cambiar propiedades de un widget desde Python — la posición de un
`CanvasPanelSlot`, por ejemplo: el objeto en memoria cambia, el paquete no se
ensucia, y un guardado normal lo salta por completo. Se perdió así el cambio de
posición de los paneles del inventario; se recuperó porque dio por comparar la
hora del fichero.

**Regla: un guardado no está hecho hasta que lo dice el disco.** Comprobarlo
cuesta una línea, y es la única comprobación que ha funcionado las tres veces:

```python
import os, time
f = 'Content/SpaceMount/UI/WBP_InventoryTest.uasset'
time.strftime('%H:%M:%S', time.localtime(os.path.getmtime(f)))
```

Si la hora no es de hace un momento, **no se ha guardado**, diga lo que diga el
editor y devuelva lo que devuelva la llamada.

---

## 2. Ramas

| Rama | Para qué |
|---|---|
| `main` | estado estable. Siempre compila y abre el editor. |
| `feat/<cosa>` | una funcionalidad nueva: `feat/arrastre-inventario` |
| `fix/<cosa>` | un arreglo: `fix/toggle-menu-parpadea` |
| `art/<cosa>` | trabajo de arte: `art/astronauta-rig` |

```bash
git switch main
git pull                                  # ponte al día antes de empezar
git switch -c feat/arrastre-inventario     # crea y entra
# ... trabajas, haces commits ...
git push -u origin feat/arrastre-inventario
```

Luego abres un Pull Request en GitHub. Nadie fusiona su propio PR sin que otro lo
mire, salvo que estéis solos.

---

## 3. Commits: qué escribir

Un commit = un cambio con sentido. No "varias cosas".

```
<tipo>(<zona>): <qué cambia, en presente>

<por qué cambia, si no es evidente>
<qué se probó y con qué números>
```

**Tipos:** `feat` (funcionalidad), `fix` (arreglo), `refactor` (sin cambio de
comportamiento), `art` (mallas, texturas, materiales), `docs`, `build`, `chore`.

**Zonas:** `inventario`, `gravedad`, `combate`, `crafteo`, `ui`, `input`,
`mapas`, `arte`, `build`.

Ejemplo real:

```
fix(ui): el menú del inventario se abría y cerraba muchas veces por pulsación

El evento de input usaba Triggered, que se repite cada fotograma mientras la
tecla está bajada: una pulsación normal daba unos 10 cambios de estado y parecía
un parpadeo. Started salta una sola vez.

Probado en PIE con tres pulsaciones seguidas: el cursor alterna
True -> False -> True, limpio.
```

Por qué tanto detalle: dentro de seis meses, el *por qué* es lo único que no
puedes deducir leyendo el código.

---

## 4. Versiones y etiquetas

Cada versión publicable lleva una **etiqueta anotada** y una entrada en
[`../CHANGELOG.md`](../CHANGELOG.md). Numeración `MAYOR.MENOR.PARCHE`:

- **MAYOR** — cambia la arquitectura (por ejemplo, migrar a GAS en el Capítulo 2).
- **MENOR** — un bloque de sistemas nuevo y funcionando.
- **PARCHE** — arreglos sobre lo que ya había.

```bash
git tag -a v0.4.0 -m "Arrastre y descarte en el inventario"
git push origin v0.4.0
```

Ver las versiones con su descripción:

```bash
git tag -n9
```

---

## 5. Rollback: volver atrás

Cuatro maneras. Elige por **si lo que quieres deshacer ya está en GitHub o no**.

### 5.1 Mirar una versión antigua sin cambiar nada

Para comprobar "¿esto funcionaba antes?". No modifica la rama.

```bash
git checkout v0.3.0        # el editor verá el proyecto tal como estaba
git switch -               # volver a donde estabas
```

> Cierra el editor antes, y vuelve a abrirlo después: Unreal no se entera de que
> los ficheros han cambiado bajo sus pies.

### 5.2 Deshacer un commit que YA está en GitHub → `git revert`

Es la forma segura. No borra historia: añade un commit nuevo que hace lo
contrario. Nadie se queda descolgado.

```bash
git log --oneline --decorate -15      # localiza el commit
git revert a1b2c3d
git push
```

Para deshacer un rango:

```bash
git revert --no-commit a1b2c3d..HEAD
git commit -m "revert: vuelta al estado de v0.3.0 (el arrastre rompía el apilado)"
```

### 5.3 Tirar trabajo local que NO has subido → `git reset`

**Destructivo.** Borra commits de tu copia. Solo si no los has empujado.

```bash
git reset --soft  HEAD~1     # deshace el commit, conserva los cambios listos
git reset --mixed HEAD~1     # deshace el commit, conserva los cambios sin añadir
git reset --hard  HEAD~1     # deshace el commit Y los cambios. No hay vuelta.
```

Antes de un `--hard`, si dudas:

```bash
git stash                    # guarda lo que tienes por si acaso
git stash list
git stash pop                # recupéralo
```

### 5.4 Recuperar UN solo fichero de una versión

Lo más habitual: un asset se rompió y el resto está bien.

```bash
git restore --source=v0.3.0 -- "Content/SpaceMount/UI/WBP_InventoryTest.uasset"
git restore --source=v0.3.0 -- Source/SpaceMount/Systems/Inventory/
```

### 5.5 Arrancar una rama desde una versión antigua

Cuando `main` ya avanzó pero necesitas arreglar algo sobre una versión vieja:

```bash
git switch -c fix/apilado-v03 v0.3.0
```

---

## 6. Cuando algo se ve raro, mira aquí primero

```bash
git log --oneline --decorate --graph -20    # qué pasó y en qué orden
git log -p -- <fichero>                     # historia de un fichero concreto
git log --follow -- <fichero>               # igual, aguantando renombrados
git blame <fichero>                         # quién tocó cada línea
git diff v0.3.0..v0.4.0 --stat              # qué cambió entre dos versiones
git reflog                                  # TODO lo que hiciste, incluso lo borrado
```

`git reflog` es la red de seguridad: después de un `reset --hard` del que te
arrepientes, ahí está el commit que creías perdido.

```bash
git reflog                      # localiza el hash
git reset --hard <hash>         # vuelve a él
```

---

## 7. Cosas de Unreal que muerden

- **Cierra el editor antes de cambiar de rama o de versión.** Unreal mantiene los
  `.uasset` en memoria; si cambian por debajo, guarda encima y pierdes el cambio.
- **`Saved/`, `Intermediate/`, `Binaries/` y `DerivedDataCache/` no están en el
  repositorio.** Se regeneran. Si tras un rollback el editor se queja, borra
  `Intermediate/` y `DerivedDataCache/` y recompila.
- **Una clase C++ nueva exige reiniciar el editor**, aunque Live Coding compile en
  caliente. Los cambios dentro de clases que ya existen sí entran al vuelo.
- **Los redirectores.** Si renombras o mueves un asset, Unreal deja un redirector.
  Antes de subir: clic derecho en la carpeta → *Fix Up Redirectors*, o el
  siguiente que clone verá referencias rotas.
- **Cuota de Git LFS.** La cuenta gratuita de GitHub da 1 GB de almacenamiento y
  1 GB de tráfico al mes. Este proyecto ocupa ~470 MB de entrada, y
  `Art/Working/CH_Astronaut.blend` son 58 MB **cada vez que se guarda**. Si se
  acerca el límite, lo primero que sobra es el arte fuente de `Art/Source/`:
  no cambia nunca y se puede volver a descargar.
