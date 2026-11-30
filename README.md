# Ranking de manos de poker - panel flotante sobre otras apps (Android)

Panel superpuesto (TYPE_APPLICATION_OVERLAY) con las manos de poker dibujadas por software.
Todo el dibujo y la logica estan en C++ (`render.h`, `jni.cpp`); Java es solo el cascaron
que Android exige para un servicio y una ventana superpuesta.

- Se muestra por encima de cualquier app: arrastrable. Tamano: botones [-] [+], pellizco con dos dedos o asa de la esquina inferior derecha.
- Minimizar: burbuja arrastrable que se pega al borde. Maximizar / restaurar.
- Cerrar (X): pide confirmacion. Notificacion persistente mientras el panel esta activo.

## Primer uso
Abre la app y concede "Mostrar sobre otras apps" (y las notificaciones en Android 13+).

## Compilar en GitHub
Sube el proyecto. El workflow `.github/workflows/android.yml` genera el APK en
**Actions > ejecucion > Artifacts > PokerRanking-apk**.
