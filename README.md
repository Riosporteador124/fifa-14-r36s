# FIFA 14 · R36S

![Dani · FIF4 14 · R36S Port](portada.webp)

**Adaptador de Dani · v2.3** · [Código del adaptador](src/) · [SHA-256 del ZIP](SHA256SUMS.txt)

> Necesitas tu propia copia del juego. Conserva los originales y una copia de tus partidas en el PC antes de preparar o actualizar el port.

**[Descargar fifa-14-r36s.zip](https://github.com/Riosporteador124/fifa-14-r36s/releases/download/r36s-2026-12-27/fifa-14-r36s.zip)** · [Lanzamientos](https://github.com/Riosporteador124/fifa-14-r36s/releases)

## Instalación

1. Extrae `FIFA 14.sh` y `fifa14/` juntos en `ports/`.
2. Copia en `fifa14/gamedata/` tu APK completo de Android 1.3.6 (136), con el motor ARMv7 y el OBB integrados. La edición de PC es incompatible.
3. Abre FIFA 14 desde Ports o usa `PREPARAR DATOS.cmd` en Windows. Si cancelas con Select + Start, vuelve a abrir el port para continuar.

El SHA-256 del APK compatible es `e682d05ca382454f0198b3377d84933ae08987c5cda705c5811711bea51c09`.

## Penales y tiros libres

Apunta con la cruceta o el stick izquierdo. También puedes usar el derecho.
Mantén B para cargar el tiro, ajusta la mira y suelta B para disparar.
La última dirección se conserva mientras mantienes B aunque sueltes el stick.
Si quieres tirar al centro, deja el stick en reposo desde antes de pulsar B.
En los tiros libres, apuntar hacia arriba también da más fuerza al golpeo.
La mira sirve de referencia. La precisión del jugador influye en el resultado.
El portero, los córneres y los saques conservan sus controles anteriores.

Interfaz y menús con navegación directa por mando (sin cursor al iniciar; cambio automático entre menús y partido). L3 alterna el cursor manual opcional si lo necesitas (p. ej. arrastrar jugadores en Plantilla).
FPS ocultos al iniciar cada sesión (muestra FPS medidos reales frente al límite activo del motor, p. ej. FPS 30.2/30). Mostrar/ocultar: R3.

Guarda antes de salir con Select + Start.

## Código del adaptador

[Ver el lanzador](src/FIFA%2014.sh) · [Explorar los scripts y la configuración](src/)

La carpeta `src/` contiene los scripts del adaptador. Para instalarlo necesitas el ZIP completo con los binarios y las bibliotecas de ejecución.
