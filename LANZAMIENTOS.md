# Lanzamientos — LMMS WebAssembly

Este archivo registra los cambios del port experimental de LMMS para navegador.

## Próximo build — módulo LMMSModule

Estado: cambios de arranque preparados; pendientes de validación mediante GitHub Actions y navegador.

### Cambios
- El HTML de inicio utiliza `window.LMMSModule` como fábrica del módulo Emscripten.
- La configuración de enlace de Emscripten usa `-sMODULARIZE=1` y `-sEXPORT_NAME=LMMSModule`.
- El HTML comprueba que `qtLoad()` y `LMMSModule` existan antes de iniciar.
- Se conserva la integración de Qt mediante `qtLoad({ qt: { entryFunction, containerElements } })`.
- Se mejoran los mensajes de carga, errores y cierre de la aplicación.
- Se añaden metadatos móviles, áreas seguras de pantalla y soporte para movimiento reducido.

### Archivos
- `web/lmms-shell.html`
- `src/CMakeLists.txt`

### Validación pendiente
1. Confirmar en el log de enlace que las opciones finales sean `-sMODULARIZE=1 -sEXPORT_NAME=LMMSModule`.
2. Confirmar que el `lmms.js` generado define la fábrica global `LMMSModule`.
3. Confirmar que el artefacto contiene `lmms.js`, `lmms.wasm` y `qtloader.js`.
4. Abrir la página publicada y comprobar que Qt carga la interfaz de LMMS sin errores de arranque.

> Esta anotación no representa una versión estable ni afirma que la ejecución en navegador ya esté validada.
