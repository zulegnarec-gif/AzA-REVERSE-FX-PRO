# AzA-REVERSA FX PRO
**Reverse Vocal Reverb FX** — plugin VST3 (C++/JUCE 8) de AzA Audio.

## Compilar en Windows 10/11 (64 bits)
Necesitas Visual Studio 2022 ("Desarrollo para el escritorio con C++"), CMake 3.22+ y Git.

    cmake -B build -A x64
    cmake --build build --config Release

Copia la carpeta `build\AzAReversa_artefacts\Release\VST3\AzA-REVERSA FX PRO.vst3`
a `C:\Program Files\Common Files\VST3\` y vuelve a escanear plugins en tu DAW.

Sin instalar nada: al subir el proyecto a GitHub, la pestaña **Actions** compila el VST3
y lo deja como descarga (artifact) en la ejecución.

## Uso
1. Inserta el plugin en la pista de voz.
2. Pulsa **CAPTURE**, reproduce la frase (máx. 10 s) y pulsa **PARAR**.
3. Ajusta los controles; el efecto se recalcula solo.
4. **PLAY / AUDITION** escucha según el selector: VOCAL REF (efecto + voz), DRY (voz) o WET (efecto).
5. Arrastra el módulo **AUDIO DRAG** a una pista. Se exporta solo el efecto (sin la voz).
6. Coloca el clip antes de la voz: la voz debe empezar donde termina la subida, más el pre-delay.

Los WAV exportados quedan en `Música\AzA-REVERSA`.

## Notas
- Es un efecto de captura: la reverb en reversa necesita la frase completa, no funciona en directo.
- Input y Output afectan la señal del plugin, no el nivel del WAV exportado.
- Licencia de JUCE: para vender el plugin revisa los términos en juce.com (AGPLv3 o licencia comercial).
