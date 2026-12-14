# Xeldi en Android (tablets)

La versión de Android es la misma aplicación Qt 6 Widgets con el **modo tablet** activado siempre.
El motor (`xeldi_engine`) no cambia: solo `src/app/` sabe de dedos y lápices.

## Instalar el APK

1. En GitHub, abre **Actions → Android APK**, entra a la última ejecución en verde y descarga el
   artefacto `Xeldi-android-arm64` (un `.zip` con `Xeldi-arm64.apk`). En las etiquetas `v*` el APK
   también se adjunta al release.
2. Pásalo a la tablet, ábrelo y permite "instalar apps de origen desconocido" para tu navegador o
   gestor de archivos.

Requisitos: Android 9 (API 28) o más nuevo, procesador ARM de 64 bits (casi todas las tablets).

## Gestos

| Entrada | Lienzo 2D | Vista 3D |
|---|---|---|
| Lápiz | Herramienta actual, con presión | Herramienta 3D |
| Goma del lápiz | Borra (vuelve a la herramienta anterior al levantar) | Acción secundaria |
| Botón lateral del lápiz | Color secundario | Acción secundaria |
| 1 dedo | Dibuja · con **Solo lápiz**: mover | Herramienta · con **Solo lápiz**: orbitar |
| 2 dedos | Pellizco = zoom, arrastrar = mover | Pellizco = zoom, arrastrar = desplazar |
| 3 dedos | — | Orbitar |
| Toque con 2 dedos | Deshacer | Deshacer |
| Toque con 3 dedos | Rehacer | Rehacer |

- **Solo lápiz** (rechazo de palma) se activa solo la primera vez que la app detecta un lápiz; se
  puede cambiar con el botón ✎ de la barra superior o en ☰ → Vista.
- Si un dedo empieza a dibujar y en seguida apoyas otro, el trazo se cancela sin dejar nada en el
  historial: era un gesto.
- Al terminar un pellizco el zoom vuelve a un número entero para que los pixeles se vean nítidos.

## Archivos

Abrir, guardar e importar/exportar usan el selector de archivos de Android. Como Android no deja
escribir un archivo "al lado" de otro, la hoja de sprites pide un segundo destino para el `.json` y el
OBJ uno para el `.mtl`.

Cuando la app pasa a segundo plano con cambios sin guardar, se guarda una copia de recuperación
interna y se restaura la próxima vez que abras Xeldi. Se borra al guardar el proyecto.

## Firma del APK

Sin configuración, el workflow firma cada APK con una llave temporal: se instala bien, pero para
instalar una versión nueva hay que **desinstalar la anterior**. Para que las actualizaciones se
instalen encima, crea una llave una sola vez y guárdala en los secretos del repositorio
(Settings → Secrets and variables → Actions):

```bash
keytool -genkeypair -keystore xeldi.keystore -alias xeldi -keyalg RSA -keysize 2048 -validity 10000
base64 -w0 xeldi.keystore   # -> secreto ANDROID_KEYSTORE_BASE64
```

- `ANDROID_KEYSTORE_BASE64`: el keystore en base64.
- `ANDROID_KEYSTORE_PASSWORD`: su contraseña.
- `ANDROID_KEY_ALIAS`: el alias (`xeldi` si lo omites).

Guarda el `.keystore` fuera del repositorio: si se pierde, no se puede actualizar la app instalada.

## Compilar a mano

Necesitas Qt 6.8 para Android (arm64) **y** Qt 6.8 de escritorio (herramientas del host), el SDK de
Android, el NDK r26b y JDK 17. Con [aqtinstall](https://github.com/miurahr/aqtinstall):

```bash
pip install aqtinstall
aqt install-qt linux desktop 6.8.3 linux_gcc_64 -O ~/Qt
aqt install-qt linux android 6.8.3 android_arm64_v8a -O ~/Qt

~/Qt/6.8.3/android_arm64_v8a/bin/qt-cmake -S . -B build-android -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DQT_HOST_PATH=$HOME/Qt/6.8.3/gcc_64 \
  -DANDROID_SDK_ROOT=$ANDROID_SDK_ROOT \
  -DANDROID_NDK_ROOT=$ANDROID_SDK_ROOT/ndk/26.1.10909125
cmake --build build-android --target apk
```

El APK sin firmar queda en `build-android/src/app/android-build/build/outputs/apk/release/`.
Para depurar en una tablet conectada por USB es más cómodo `-DCMAKE_BUILD_TYPE=Debug` (el APK de
depuración ya viene firmado) y `adb install -r`.

## Probar la interfaz táctil sin tablet

```bash
./build/src/app/xeldi --tablet
```

abre la misma disposición en una ventana de 1280×800. Las pruebas `test_ui_tablet` simulan dedos y
lápiz con eventos sintéticos de Qt.

## Qué falta

- Probarlo en tablets reales (Samsung, Lenovo, Xiaomi…) y ajustar tamaños y sensibilidad.
- Solo arm64; añadir x86_64 si hace falta para emuladores.
- Teclado en pantalla para renombrar capas y tags funciona, pero los diálogos son los de escritorio.
