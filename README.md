# Raizer · bvrco.flp

Efecto VST3 para hacer risers en reversa rapido: graba lo que suena en el canal, aplica reversa, gate (troceado),
reverb, pitch, filtro y fade, y arrastra el WAV resultante al playlist de FL Studio.

## Seleccionar y recortar la toma

Tras grabar, el visor muestra la toma cruda (arriba) y el resultado procesado (abajo). Arrastra sobre la toma para
elegir la parte que lleva el efecto (manijas para ajustar, arrastrar dentro para mover, doble clic = todo).
**RECORTAR** corta la toma a esa seleccion y **DESHACER** la restaura. El efecto, la vista previa y el WAV exportado
usan solo la parte seleccionada.

## Obtener el .vst3 sin instalar nada (GitHub Actions)

1. Crea una cuenta en https://github.com (gratis) y un repositorio nuevo, por ejemplo `raizer` (privado esta bien).
2. En el repositorio: **Add file > Upload files**, arrastra TODO el contenido de esta carpeta
   (incluida `.github`) y pulsa **Commit changes**.
3. Ve a la pestana **Actions**. Se ejecuta "Compilar Raizer (Windows)". Tarda unos 10-15 minutos la primera vez.
4. Cuando termine (circulo verde), entra en esa ejecucion y descarga **Raizer-Windows** en "Artifacts".
5. Descomprime y sigue `INSTALAR.txt`.

Si no ves la carpeta `.github` tras subir los archivos: en el repo, **Add file > Create new file**, escribe como nombre
`.github/workflows/build.yml` y pega el contenido de ese archivo.

## Compilar en tu PC

Instala Visual Studio 2022 (carga de trabajo "Desarrollo para el escritorio con C++") y CMake, y ejecuta `build.bat`.
El resultado queda en `build\Raizer_artefacts\Release\VST3\Raizer.vst3`.

## Licencia de JUCE

Raizer usa JUCE 7. Para compartirlo, JUCE exige: publicar el codigo fuente bajo AGPLv3/GPLv3 (este proyecto completo),
o tener una licencia de JUCE. Para pruebas privadas con amigos, entregales tambien este codigo fuente (o el repo).
