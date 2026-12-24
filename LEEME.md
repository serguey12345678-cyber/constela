# Constela (VST3)

## Compilar gratis en GitHub
1. Crea un repositorio en github.com y sube el CONTENIDO de esta carpeta, incluida `.github` (en Mac se ve con Cmd+Shift+.).
2. Abre la pestaña Actions y espera a que "build" termine en verde.
3. Descarga Constela-Windows (contiene `Installer.exe`) o Constela-macOS (descomprime hasta ver `Constela.vst3`).

## Instalar
- Windows: abre `Installer.exe`. Si Windows muestra un aviso de SmartScreen: Más información > Ejecutar de todas formas.
- macOS: cópialo en `/Library/Audio/Plug-Ins/VST3` y ejecuta en Terminal:
  `sudo xattr -cr "/Library/Audio/Plug-Ins/VST3/Constela.vst3"`

## Ableton Live 11 Intro
Preferencias > Plug-ins > activa "Use VST3 Plug-in System Folders" y pulsa Rescan.
Arrastra Constela a una pista MIDI.

Para ver lo que tocas en OTRO instrumento: pon Constela en una segunda pista MIDI, en "MIDI From" elige la pista
del instrumento, Monitor "In", y apaga EP.

## Alternativa sin GitHub (Windows)
1. Instala Visual Studio Community ("Desarrollo para el escritorio con C++"), Git e Inno Setup.
2. Extrae esta carpeta en una ruta corta, como C:\Constela.
3. Doble clic en `compilar.bat`. Al terminar aparece `Installer.exe` en la carpeta.
