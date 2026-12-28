<h1 align="center">FIFA 14</h1>
<p align="center"><strong>Port por Dani · R36S y R36 Max</strong><br>Android · v2.3 · ≈ 29,5 FPS estimados</p>
<p align="center">
  <a href="https://github.com/Riosporteador124/fifa-14-r36s/releases/tag/r36s-2026-12-27"><img src="portada.webp" width="620" alt="Dani · FIF4 14 · R36S Port"></a>
</p>
<p align="center">
  <a href="https://github.com/Riosporteador124/fifa-14-r36s/releases/download/r36s-2026-12-27/fifa-14-r36s.zip"><img src="https://img.shields.io/badge/Descargar_port-ZIP-c81f35?style=for-the-badge" alt="Descargar port en ZIP"></a>
  <a href="https://riosporteador124.github.io/ports-by-dani/#ports"><img src="https://img.shields.io/badge/Ports_by_Dani-Catálogo-24292f?style=for-the-badge" alt="Catálogo de Ports by Dani"></a>
</p>
<p align="center"><a href="#instalación">Instalación</a> · <a href="#controles">Controles</a> · <a href="#partidas-y-diagnóstico">Ayuda</a> · <a href="https://github.com/Riosporteador124/fifa-14-r36s/releases/tag/r36s-2026-12-27">Ver release</a></p>

**Sistemas compatibles según Dani** · dArkOSClone · ArkOSClone · dArkOSRE · dArkOSEN · DavOS

**Port de Dani · v2.3** · Juega la edición Android con mando físico. La navegación cambia automáticamente entre los menús y el partido. La versión 2.3 permite apuntar y cargar penales y tiros libres.

**Estado en PortsDani · 100 % · Publicado**

[Rendimiento](#compatibilidad-y-rendimiento) · [Código](#código-del-port) · [Contribuidores](#contribuidores) · [Licencias](#licencias-y-créditos)

> Necesitas tu propia copia del juego. Descarga **fifa-14-r36s.zip** en Releases. Los archivos automáticos «Source code» de GitHub solo contienen el repositorio. Respalda tus partidas y datos originales antes de instalar.

| Requisito | Detalle |
|---|---|
| Edición de entrada | Android 1.3.6 (136) · APK completo con OBB y ARMv7 |
| Firmware compatible | **DavOS** · Compatibilidad indicada por Dani |
| Sistema | Linux ARM con ejecución ARMhf de 32 bits |
| Port | 116.7 MiB de descarga · 281.2 MiB descomprimido, sin contar tus datos |
| Carpeta de entrada | `ports/fifa14/gamedata/` |

## Instalación

1. Descomprime el ZIP del port en `ports/`. Deja `FIFA 14.sh` junto a la carpeta `fifa14/`.
2. Coloca **un solo APK completo** en `ports/fifa14/gamedata/`. Debe contener el OBB y el motor ARMv7 de `com.ea.game.fifa14_row`. Un XAPK solo sirve si contiene esa misma edición completa.
3. Abre **FIFA 14** desde Ports. Select + Start cancela la preparación. Vuelve a abrir para continuar. En Windows puedes usar `fifa14/PREPARAR DATOS.cmd`.
4. Para comprobar el mando, abre **Jugar → Partido rápido**, cambia de equipo con R1 y confirma con A.

**SHA-256 del APK base** · `e682d05ca382454f0198b3377d84933ae08987c5cda705c5811711bea51c09`. Este valor identifica el APK de entrada. El ZIP del port tiene una suma distinta.

> Guarda el APK en el PC. En la consola, el preparador elimina de `gamedata/` los archivos de entrada usados cuando termina y verifica la instalación. Si falla o se cancela, los conserva para reanudarla. No crea copias de seguridad automáticas.

## Controles

### Partido

| Botón | Con el balón | Sin el balón |
|---|---|---|
| Cruceta o stick izquierdo | Mover al jugador | Mover al jugador |
| A | Pase | Cambiar de jugador |
| B | Tiro | Entrada deslizante |
| X o L1 | Pase al hueco | Llamar a un segundo defensor |
| Y o R1 | Esprintar | Presionar al rival |
| Start | Pausa | Pausa |

### Menús y plantilla

| Control | Acción |
|---|---|
| Cruceta o stick izquierdo | Mover la selección y recorrer listas |
| A | Confirmar o avanzar en el carrusel de equipos, camisetas o tiempo |
| B | Volver |
| Start | Confirmación rápida de OK o Jugar |
| L1 / R1 | Cambiar de pestaña o recorrer el carrusel |
| X / Y, L2 / R2 o stick derecho | Cambiar de página, girar el carrusel o desplazar listas |
| L3 (pulsar el stick izquierdo) | Alternar el cursor libre. Para arrastrar un jugador, mantén A mientras mueves el cursor y suelta A en el destino. |
| R3 (pulsar el stick derecho) | Mostrar u ocultar los FPS. El contador empieza oculto. |
| Select + Start | Salir del juego. Guarda antes de cerrar. |

### Penales y tiros libres en v2.3

1. Apunta con la cruceta o cualquiera de los dos sticks. Para tirar al centro, deja los controles en reposo **antes** de pulsar B.
2. Mantén **B** para cargar. Puedes corregir la mira. Si sueltas el stick, se conserva la última dirección mientras mantengas B.
3. Suelta **B** para disparar. En los tiros libres, apuntar arriba también aumenta la fuerza. La precisión del futbolista afecta el resultado.

El cambio entre menús y partido es automático. El cursor libre se desactiva al volver al campo. El portero, los córneres y los saques conservan el esquema anterior.

## Compatibilidad y rendimiento

| Escena | Mediana en R36S Max |
|---|---|
| Penales | 29,98 FPS |
| Partido rápido | Alrededor de 29 FPS |

La trayectoria de los penales se comprobó en consola. Para los tiros libres se simularon 27 secuencias del motor. Queda pendiente comprobar una falta real durante un partido. Hay pruebas en dArkOS4Clone y falta validar físicamente la versión 2.3 en dArkOS RE.

Las cifras de la guía de PortsDani corresponden a estas escenas. El rendimiento puede variar según la zona, la temperatura y el firmware.

El motor se ejecuta en ARM de 32 bits. El kernel debe admitir ARMhf aunque el sistema sea ARM64. El contador muestra los FPS medidos frente al límite de 30. Una lectura de 24/30 indica 24 FPS en ese momento.

El LEEME registra pruebas de navegación de v2.2 en R36S Max con dArkOS, RK3326 y pantalla de 720 × 720. La revisión v2.3 añade los tiros a balón parado. Otros firmwares y mods requieren comprobación individual.

### Mod de datos opcional

Prueba primero la base. Coloca en `fifa14/gamedata/mod/` un único `main.136.com.ea.game.fifa14_row.obb` compatible o un APK o ZIP que contenga ese OBB. El mod sustituye datos del juego y mantiene el motor y el esquema de mando. Para quitarlo, retira el mod, vuelve a poner el APK base en `gamedata/` y repite la preparación.

## Partidas y diagnóstico

Conserva `fifa14/userdata/`, `fifa14/home/` y `fifa14/saves/` si existen y haz una copia de la carpeta completa antes de actualizar. Si vuelve al menú, guarda `fifa14/log.txt` antes de intentar otro arranque.

| Síntoma | Qué revisar |
|---|---|
| La preparación rechaza el APK | Comprueba el SHA-256, el OBB integrado y la versión 136. Empieza sin mods. |
| Se cierra al iniciar el motor | En la carpeta más reciente de `reports/run-*/`, revisa `game-dependencies.txt`, `graphics-audio.txt` y `game.log`. |
| Falla la integridad | Consulta `integrity.log` y vuelve a extraer el port completo. |
| No puedes mover jugadores en Plantilla | Activa el cursor con L3 y arrastra con A. Pulsa L3 de nuevo para volver a la navegación normal. |

## Verificar la descarga

Compara el resultado con [SHA256SUMS.txt](SHA256SUMS.txt) antes de descomprimir. Si difiere, vuelve a descargar el ZIP de esta revisión.

<details>
<summary>Comandos para Windows y Linux</summary>

Desde la carpeta de descargas, en PowerShell

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath '.\fifa-14-r36s.zip'
```

En Linux

```bash
sha256sum fifa-14-r36s.zip
```

SHA-256 del port · `c1383c6e0d245cbd809c7019839ad5c2d9630f86a37b347d92e241e9181bcb32`

</details>

## Código del port

[Lanzador](src/FIFA%2014.sh) · [Entrada y controles](src/fifa14/source/controls.c) · [Preparador](src/fifa14/preparar.py) · [Gestión de datos de entrada](src/fifa14/cleanup_sources.py) · [Compatibilidad](src/fifa14/compat/portcompat.sh)

La carpeta [src/](src/) recoge archivos del port para consulta. El ZIP de Releases incluye además los ejecutables, bibliotecas y herramientas de esta revisión.

Para [informar de un problema](https://github.com/Riosporteador124/fifa-14-r36s/issues), indica consola, firmware, versión del port, edición de entrada y pasos para reproducirlo. Adjunta solo el fragmento pertinente del registro después de quitar datos personales. Evita subir archivos del juego o partidas.

<details>
<summary>Plantilla para informar de un problema</summary>

```text
Juego y revisión del port —
Modelo de consola y firmware —
Versión del juego original —
Preparación en consola o Windows —
Instalación nueva o actualización —
Zona, misión o menú donde ocurrió —
Tiempo aproximado desde que abrí el juego —
Pasos para repetir el problema —
Resultado esperado y qué ocurrió —
FPS medidos, si corresponde —
Registro o captura adjunta —
```

</details>

## Contribuidores

- **[Dani](https://github.com/Riosporteador124)** · Autor y responsable de la adaptación.
- **ChatGPT (OpenAI)** · Asistencia con IA en la revisión técnica y la documentación.
- **Gemini (Google)** · Asistencia con IA durante el desarrollo del proyecto.

## Licencias y créditos

Este proyecto es independiente. Los nombres y recursos del juego pertenecen a sus respectivos titulares. Los avisos de cada componente se conservan por separado.

- **Cargador nativo** · [Avisos de procedencia y autores](avisos/license/ea-native-host-NOTICE.md) y [GNU GPL v3](avisos/license/ea-native-host.txt). El aviso acredita a EapRules y detalla los componentes con licencias propias.
- **NextOS** · [Aviso original](avisos/licenses/NextOS-NOTICE.md) y [GPL v3](avisos/licenses/NextOS-LICENSE). El [aviso de Dani](avisos/licenses/ADAPTER-NOTICE.txt) explica las referencias heredadas a otros proyectos.
- **Dependencias** · [Avisos de las bibliotecas Linux](avisos/license/libraries/). En el ZIP se conservan las licencias de Python en `_preparador/` y `console-preparer/` y los paquetes de fuentes en `source/`.

[Ver los avisos incluidos](avisos/) · [Volver a los controles](#controles)
