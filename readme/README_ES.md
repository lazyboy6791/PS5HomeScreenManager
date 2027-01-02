<div align="center">

<img src="../assets/banner.png" alt="Home Screen Manager">

---

🇩🇪 [Deutsch](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_DE.md) · 🇬🇧 [English](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/README.md) · 🇪🇸 **Español** ·  🇫🇷 [Français](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_FR.md) · 🇮🇹 [Italiano](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_IT.md) · 🇧🇷 [Português](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_PT.md) · 🇹🇷 [Türkçe](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_TR.md)

---

**Solo hace todo en la pantalla de inicio de tu PS5.**<br>
Crea carpetas; fuentes, temas, música, avatares e iconos personalizados,<br>fondos fijos y animados; reorganiza, cambia el nombre y oculta cualquier icono, y mucho más...

![Platform Playstation 5](https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&amp;logo=playstation)
![Tested on FW 13.60](https://img.shields.io/badge/tested-FW%2013.60-2ea44f)
![Version 2.6](https://img.shields.io/badge/version-2.6-7a4bf2)
![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-555)

</div>

---

<div align="center">
<details>
<summary><b>📸 Haz clic para ver algunas capturas de pantalla 📸</b></summary>
<br>
<div align="left">
<b>Diseño de carpeta "Cuadrícula 2x2"</b>
<img src="../assets/screenshot004.png" alt="Diseño de carpeta Cuadrícula 2x2">
<br>
<b>Diseño de carpeta "Cuadrícula 3x3"</b>
<img src="../assets/screenshot005.png" alt="Diseño de carpeta Cuadrícula 3x3">
<br>
<b>Diseño de carpeta "Destacado"</b>
<img src="../assets/screenshot002.png" alt="Diseño de carpeta Destacado">
<br>
<b>Diseño de carpeta "Pila"</b>
<img src="../assets/screenshot003.png" alt="Diseño de carpeta Pila">
<br>
<b>Vista Iconos en una carpeta abierta</b>
<img src="../assets/screenshot006.png" alt="Vista Iconos en una carpeta abierta">
<br>
<b>Vista Compacta en una carpeta abierta</b>
<img src="../assets/screenshot007.png" alt="Vista Compacta en una carpeta abierta">
<br>
<b>Vista Lista en una carpeta abierta</b>
<img src="../assets/screenshot008.png" alt="Vista Lista en una carpeta abierta">
<br>
<b>Los iconos de PS Store, PS+ y Centro de bienvenida abren lo que quieras</b>
<img src="../assets/screenshot001.png" alt="Los iconos de PS Store, PS+ y Centro de bienvenida abren lo que quieras">
<br>
</details>
</div>
</div>

---

> [!IMPORTANT]
> Tus cambios en la pantalla de inicio se mantienen aunque la PS5 no tenga el jailbreak. Home Screen Manager los escribe en la propia base de datos de la consola, así que sobreviven a los reinicios. Algunas funciones, como abrir carpetas, solo funcionan si Home Screen Manager está cargado después del jailbreak, mediante autoload, un payload manager o el icono de la pestaña Multimedia. Lee la [Guía de instalación](#installation-guide) para más detalles. Para la mejor experiencia, abre el menú de HSM desde un PC o móvil en la misma red que la PS5 en `http://<PS5-IP>:9797`.

<a name="home-screen-manager-features"></a>
## Funciones de Home Screen Manager

**¡NUNCA SE BORRA NADA! ¡SE HACE UNA COPIA DE SEGURIDAD DE TODO! ¡CADA CAMBIO SE PUEDE DESHACER!**

   - **[Guía de instalación](#requirements)**
   - **[Crea tus propias carpetas](#folders)**
   - **Cambiar el nombre de cualquier icono**
   - **Ocultar cualquier icono**
   - **[Reorganizar iconos y carpetas](#rearrange-tiles-and-folders)**
   - **Mover iconos entre pestañas**
   - **Imágenes personalizadas en cualquier icono o carpeta**
   - **Iniciar cualquier juego o aplicación desde el menú, en PC o móvil**
   - **[Iconos de PS Store, PS+ y Centro de bienvenida personalizados](#ps-store-ps-and-welcome-hub-tiles)**
   - **[Fondos personalizados en cualquier icono o carpeta](#wallpapers)**
   - **[Fondos animados](#animated-backgrounds)**
   - **[Foto de perfil personalizada (avatar)](#profile-pictures)**
   - **[Música de inicio personalizada](#home-screen-music)**
   - **[Fuente del sistema personalizada](#system-font)**
   - **[Limpiar nombres de juegos](#clean-up-game-names)**
   - **[Autoload silencioso](#start-up-options)**
   - **[Exportar e importar todas tus personalizaciones](#export--import)**
   - **[Aplicación de PlayStation 5](#playstation-5-app)**
   - **Modo claro y modo oscuro**
   - **Menú en 7 idiomas**


<a name="requirements"></a>
## Requisitos

- Una PS5 con jailbreak (probado en el firmware **13.60**)
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) y/o [ShadowMount+](https://github.com/drakmor/ShadowMountPlus)
- `HomeScreenManager.elf` y/o **PPSA979797.zip** de la página de [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) o [Recomp Store](https://recompstore.com/game/SUB8268)


<a name="installation-guide"></a>
## Guía de instalación

Hay 2 formas de instalar Home Screen Manager. Para mejores resultados usa las dos, pero tendrás que actualizarlas por separado.

**Método 1:** inicia [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) en la PlayStation 5 y añade el último `HomeScreenManager.elf` de la página de [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases) de una de estas formas:
   - **En Payload Manager:** ve a **Settings > Multiple Payload Sources > Manage Sources**, añade [esta URL](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/payloads.json) y descárgalo desde ahí. Con este método también se encuentran las actualizaciones.
   - **Móvil o PC:** en la misma red que la PS5, abre `http://<PS5-IP>:8084`, ve a **Get Payloads > Upload ELF Payload** y elige el archivo en tu dispositivo.
   - **Unidad USB:** copia el archivo a la raíz de una unidad exFAT o FAT32, en Payload Manager ve a **Settings > Scan USB Payloads** y luego a **Get Payloads > USB Storage > Copy to Internal**.
   - **FTP o gestor de archivos:** copia el archivo de tu dispositivo a `/data/pldmgr/payloads/`.
   - Inicia **HomeScreenManager** desde Payload Manager.
   - El menú se abre en el navegador de la PS5 y también se puede abrir desde un PC o móvil en la misma red que la PS5 en `http://<PS5-IP>:9797`.
>  [!Note]
> Añade HSM al autoloader de Payload Manager para que sus funciones estén siempre disponibles.
> - En Payload Manager, ve a **Autoload > Add Item to Sequence** y elige **HomeScreenManager**.
> - En Home Screen Manager, abre las **Opciones de inicio** y elige **Silencioso al iniciarse por Autoload**.
> - A partir de entonces, HSM se inicia en silencio en segundo plano. El menú sigue disponible desde un PC o móvil en la misma red que la PS5 en `http://<PS5-IP>:9797`, y el menú en el navegador de la PS5 también se puede abrir volviendo a iniciar HSM desde Payload Manager o desde el **icono de la pestaña Multimedia**, como se describe en el **Método 2**.

**Método 2:** instalar un icono en la pestaña Multimedia de la PS5
   - Descarga el último **PPSA97979.zip** de la página de [Releases](https://github.com/lazyboy6791/PS5HomeScreenManager/releases), [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) o [Recomp Store](https://recompstore.com/game/SUB8268)
   - Copia la **carpeta PPSA97979** descomprimida a `/data/homebrew/` en tu PS5 mediante **FTP o gestor de archivos**.
   - Cuando termine, [ShadowMount+](https://github.com/drakmor/ShadowMountPlus) la detectará e **instalará un icono en la pestaña Multimedia**
   - Pulsa el icono y Home Screen Manager se cargará
   - El menú se abre en el navegador de la PS5 y también se puede abrir desde un PC o móvil en la misma red que la PS5 en `http://<PS5-IP>:9797`.
>  [!IMPORTANT]
> Si usas solo el método 2, siempre tendrás que iniciar HSM a mano después del jailbreak para usar sus funciones.

<a name="getting-started"></a>
## Primeros pasos

| Para... | Haz esto |
|---|---|
| Ocultar un icono | Búscalo con el cuadro de búsqueda o los filtros de pestaña y pulsa **Ocultar**. **Mostrar** lo vuelve a poner. |
| Crear una carpeta | Pulsa **Crear una carpeta nueva**, ponle un nombre, elige pestaña y color, toca los juegos y pulsa **Guardar carpeta**. |
| Cambiar el nombre de un icono, o su imagen o fondo | Pulsa **Editar** a su lado. |
| Iniciar un juego o una aplicación | Pulsa **Abrir**. También funciona con los ocultos. |
| Ver tus cambios | Lo oculto y las carpetas aparecen después de abrir y cerrar cualquier juego, o de reiniciar. Los nombres, imágenes y fondos aparecen después de **Actualizar la pantalla de inicio ahora**. |

<a name="the-menu"></a>
## El menú

1. **Carpetas e iconos**
2. **Opciones de carpetas e iconos**
3. **Iconos de PS Store, PS+ y Centro de bienvenida**
4. **Fondos**
5. **Fondos animados**
6. **Fotos de perfil**
7. **Música de la pantalla de inicio**
8. **Fuente del sistema**
9. **Limpiar nombres de juegos**
10. **Opciones de inicio**
11. **Ajustes de actualización**
12. **Exportar e importar**
13. **Ajustes avanzados**

La lista **Idioma** de arriba, debajo del botón Modo claro, muestra el menú, las páginas de las carpetas y las notificaciones de la consola en inglés, alemán, francés, español, portugués, italiano o turco. **Igual que la consola** (predeterminado) sigue el idioma de la PS5; un idioma sin lista se muestra en inglés. El registro se queda en inglés.

<a name="folders"></a>
## Carpetas

Una carpeta es un icono en la pestaña **Juegos** o **Multimedia**. Al seleccionarla se abre una página que se parece a la Biblioteca de juegos: elige un juego y se inicia.

- Los juegos de una carpeta se ocultan de la pantalla de inicio. Un juego puede estar en más de una carpeta y sigue oculto mientras esté en alguna de ellas. Sácalo de su última carpeta y vuelve, salvo que lo hubieras ocultado antes.
- Dale un color a la carpeta (**Estilo PS5** es una mezcla fija de los colores del anillo de resaltado de la PS5), o elige la muestra de cuadros para **sin color** (transparente).
- Usa los juegos como imagen de la carpeta (cinco estilos: Cuadrícula 2×2, Cuadrícula 3×3, Pila, Destacado, Única), o elige tu propia imagen y fondo. Cada imagen que eliges abre primero una ventana de recorte y zoom.
- **Mostrar juegos al azar en la portada de la carpeta**, **Color al azar** y **Diseño al azar** (en el editor de carpetas, para la imagen automática; cada una se puede marcar sola) cambian la portada de vez en cuando: otros juegos de la carpeta, otro de los doce colores lisos, otro diseño (Cuadrícula 2×2, Cuadrícula 3×3, Pila o Destacado; no Única). Cambian cuando se abre la carpeta y cuando empieza un juego, como mucho con la frecuencia que permite **Cambiar cada** (**Predeterminado**: cada vez, o de 5 a 120 minutos). Cada juego y cada color aparece antes de que se repita alguno, y el color y el diseño que elegiste se guardan para cuando las desmarques. La nueva portada se ve cuando la pantalla de inicio se vuelve a dibujar, por ejemplo al volver de un juego. Con tu propia imagen, las tres se desmarcan y quedan en gris. Un juego que ya no está instalado se quita de la portada solo (al iniciar Home Screen Manager y al abrir la carpeta), al azar o no.
- Las aplicaciones web como Payload Manager también pueden ir en carpetas. Al seleccionar una se abre su página.
- Si hay otro juego en marcha, la página de la carpeta pregunta antes de cerrarlo.
- La cruceta funciona en la página de la carpeta. Al abrir una carpeta se resalta el primer juego, la cruceta mueve el resaltado y X inicia el juego resaltado. Al mover el puntero, este vuelve a tomar el control.
- La página de la carpeta muestra arriba la imagen y el nombre de la carpeta, una fila con el número, el botón **Ordenar por** y el menú **Vista** (**Iconos** con las imágenes, **Compacta** con la imagen y el título en una fila, o **Lista** solo con los títulos) y a su lado un menú para **Iconos por fila** (Iconos, de 5 a 10, 6 por defecto) o **Columnas** (Compacta y Lista, de 1 a 3, 1 por defecto); tus elecciones se recuerdan. Debajo de los juegos está el enlace **Editar esta carpeta en Home Screen Manager**. Cada uno se puede desactivar en las **Opciones de carpeta**. **Color de resaltado**, en la fila de **Ordenar por** de la página de la carpeta, fija el color del resaltado alrededor del juego seleccionado: **Estilo PS5** (predeterminado, el anillo en movimiento que usa la propia Biblioteca de juegos de la PS5), blanco, dorado, azul PlayStation o uno de los colores de carpeta.
- **Ordenar por** es un menú desplegable: Nombre, Usados recientemente o Fecha de instalación, cada uno ↑ o ↓, o **Personalizado**, el orden del editor de carpetas (el editor muestra primero los juegos de la carpeta, con ▲▼ para moverlos). Ordenar por, Vista, Iconos por fila / Columnas y Color de resaltado se guardan para cada carpeta por separado, en la consola, así que son iguales en la PS5 y en tu móvil, y las copias de seguridad los conservan. **Predeterminado**, la primera opción de cada menú, vuelve a los ajustes de carpeta predeterminados. Mover juegos con ▲▼ en el editor pone la carpeta en **Personalizado** al guardar. **Usar también este color como color de fondo dentro de esta carpeta** (bajo el color en el editor de carpetas, no para Estilo PS5 ni sin color) da a la carpeta abierta un fondo del color de la carpeta, en modo oscuro y claro.
- Una carpeta se queda en la pestaña en la que se creó. La pestaña se elige al crearla; la página de edición no tiene elección de pestaña. Para tener una carpeta en la otra pestaña, crea una nueva allí.
- Añadir un icono pasa por el instalador de la consola, que suele tardar unos 10 segundos pero puede tardar hasta unos 100 segundos en firmwares más nuevos. El editor de carpetas lo avisa encima de sus botones, el menú muestra **Creando carpeta…** y espera, y Home Screen Manager sigue respondiendo mientras tanto. Durante la instalación, la consola vuelve a mostrar los juegos ocultos en carpetas; Home Screen Manager vuelve a ocultar cada uno enseguida. La carpeta nueva o cambiada aparece sin reiniciar la pantalla de inicio. Guardar una carpeta sin cambiar nada no hace nada y dice **No se ha cambiado nada**.
- Editar una carpeta que ya existe (nombre, color, juegos, imagen) se escribe directamente en la base de datos de la pantalla de inicio siempre que es posible, lo que tarda segundos. Crear una carpeta, cambiar su fondo, o una carpeta cuyo icono no se puede actualizar así, pasan por el instalador.

<a name="wallpapers"></a>
## Fondos

Abre **Fondos** para dar el mismo fondo a muchos juegos de una vez. Primero muestra lo que va a hacer, hace una copia de la base de datos de la pantalla de inicio (`app.db.before-bulk`) antes de escribir nada, y reinicia la pantalla de inicio sola al terminar, con un mensaje y un contador mientras trabaja.

Elige una imagen (de una unidad USB, tu móvil o PC, o la carpeta de imágenes). Home Screen Manager la recorta a 16:9 desde el centro, muestra el resultado con avisos si es pequeña o no es 16:9, y lista cada juego con una casilla y los botones **Seleccionar todo** / **No seleccionar nada**. La lista está ahí en cuanto abres la sección, y al principio no hay nada marcado. También se listan las aplicaciones, carpetas e iconos del sistema que admiten un fondo. Los juegos sin entrada de fondo en la base de datos no pueden tenerlo y se omiten, y las carpetas no se incluyen. **Sobrescribir los fondos que ya he puesto** está desactivado por defecto, para que tu propio trabajo nunca se deshaga por accidente.

La imagen se convierte una vez por cada formato de archivo y el resultado se comparte entre los juegos (enlazado cuando la unidad lo permite, copiado si no), así que una biblioteca grande tarda segundos o minutos, no horas. El registro dice cuántos archivos se enlazaron y cuántos se copiaron. Si el almacenamiento de la consola está casi lleno, la tarea se detiene sola y lo hecho se queda. **Usar el original en todos** vuelve a poner cada fondo original, con el mismo mensaje y contador.

**Juegos sin entrada de fondo.** Están en la lista normal como los demás y también reciben tu imagen cuando los marcas: HSM rellena sus huecos vacíos en la base de datos de la pantalla de inicio, en el formato que usan los demás iconos en el mismo lugar (el registro dice lo que encontró y eligió). Llevan la nota "juego sin fondo propio", porque **Usar el original** no les devuelve ningún fondo. Los iconos del sistema (Biblioteca de juegos, Galería de contenido multimedia, etc.) no se incluyen: la pantalla de inicio no conserva un fondo que se les dé.

**Carpetas.** Tus carpetas aparecen como un grupo aparte, sin marcar al principio (**Seleccionar todo** las incluye). Una imagen va en cada carpeta que marques, y todas las carpetas se registran en la consola de una vez, así que es rápido. **Sobrescribir** y **Usar el original** también funcionan con carpetas.

**Iconos del sistema.** PlayStation Plus, PlayStation Store, TV y vídeo, Música, Todas las aplicaciones, Centro de bienvenida, Biblioteca de juegos, Galería de contenido multimedia, Biblioteca de aplicaciones, Share Play, Reproductor de discos, Disco no compatible y Uso a distancia (13 iconos) también pueden tener un fondo, uno a uno (**Editar** junto al icono) o junto con el resto. La consola guarda estos fondos como archivos en `/system_ex/vsh_asset`, así que HSM escribe su imagen allí en el mismo tipo de archivo. La primera vez que se cambia un icono, su archivo original se copia a `/data/homescreenmanager/sysbg`, y **Usar el original** devuelve esa copia byte a byte (**Usar el original en todos** también los cubre). La pantalla de inicio muestra un fondo nuevo después de reiniciarse, y un cambio en estos archivos puede necesitar un reinicio de la consola en algunos firmwares.

**Fondo predeterminado.** Debajo de **Sobrescribir los fondos que ya he puesto** hay una opción más, **Cambiar el fondo predeterminado de la PS5**. Es el archivo de fondo principal de la consola (`bg_hub_default.dds.zst`, junto a los de los iconos del sistema), la imagen que muestran todos los juegos y aplicaciones sin fondo propio, incluidos aquellos cuyas entradas HSM no puede rellenar. Márcala y pulsa Aplicar para usar tu imagen ahí. Funciona como un icono del sistema: el original se guarda, **Usar el original en los seleccionados** (con la opción marcada) o **Usar el original en todos** lo devuelve byte a byte, y la pantalla de inicio puede necesitar un reinicio para mostrarlo. Solo aparece si la consola tiene ese archivo.

**Imágenes de los iconos del sistema.** La imagen de PlayStation Store, PlayStation Plus, Biblioteca de juegos, Biblioteca de aplicaciones, Galería de contenido multimedia, Centro de bienvenida, TV y vídeo, Música y Todas las aplicaciones se puede cambiar en el editor como la de un juego (**Editar** junto al icono, solo ahí, no en el cambio en bloque). Estas imágenes son archivos de la consola (`icon0.png` dentro de la carpeta propia del icono en `/system_ex/rnps/apps`, o en `/mnt/rnps/apps` en firmwares que guardan una copia activa, que se usa primero). La primera vez que se cambia un icono, su archivo se copia a `/data/homescreenmanager/sysicon`, y **Usar el original en los seleccionados** (con la opción marcada) o **Usar el original en todos** lo devuelve byte a byte (**Usar el original en todos** también los cubre). La pantalla de inicio muestra una imagen nueva después de reiniciarse.

<a name="animated-backgrounds"></a>
## Fondos animados

**Fondos animados** reproduce un vídeo como fondo de la pantalla de inicio. Es [LiveShell](https://github.com/ZiZc3/LiveShell) de ZiZc3, integrado en Home Screen Manager (solo las partes que necesita, con algunos cambios, ver `third_party/animated_backgrounds`), así que no hace falta un payload aparte.

- **Vídeos.** Añade hasta 20 vídeos MP4 de hasta 300 MB cada uno desde una unidad USB de la PS5 o desde tu teléfono o PC. Cada vídeo se comprueba al añadirlo: hasta 1080p (1920x1080), H.264 hasta el nivel 4.2 o HEVC hasta el nivel 4.1, 8 bits 4:2:0, sin fragmentar y sin cortar. Todo lo demás se rechaza indicando el motivo. Después de una subida deben quedar al menos 2 GB libres en la consola. Los vídeos se guardan en `/data/homescreenmanager/animated_backgrounds/video`. Nunca se toca una carpeta `/data/LiveShell` del LiveShell real.
- **Inicio.** Marca **Mostrar el fondo animado** para al menos un usuario y pulsa **Aplicar y activar el fondo**. Cuando Home Screen Manager se inicia, el fondo animado se une a la pantalla de inicio después del **Retraso al inicio** (Ninguno, de 1 a 10 segundos en segundos enteros, o de 15 segundos a 5 minutos; 1 minuto por defecto). Se entrega al cargador ELF del puerto 9021, como un payload.
- **Usuarios.** Cada usuario tiene un cuadro. Desmarca **Mostrar el fondo animado** y ese usuario ve el fondo normal. Con el vídeo al azar desactivado, cada usuario puede tener su propio vídeo, que se reproduce cuando inicia sesión.
- **Vídeo al azar** elige un vídeo al azar cuando Home Screen Manager se inicia y cada vez que se reinicia la pantalla de inicio (también después del modo de reposo). Cada usuario recibe entonces el vídeo al azar.
- **Cuando termina un vídeo:** reproducirlo de nuevo, el siguiente vídeo en orden o el siguiente vídeo aleatorio (cada vídeo una vez antes de que se repita alguno).
- **Ocultar en Ajustes** (activado por defecto) muestra allí el fondo normal. **Ocultar mientras haya un juego abierto en segundo plano** mantiene el vídeo apagado mientras un juego está suspendido. Mientras juegas, el vídeo siempre se detiene.
- **Sonido del vídeo** (de 0 a 100, 0 por defecto): a 0 suena la música de tu pantalla de inicio. Por encima de 0, un vídeo con sonido reproduce su propio sonido y la música de la pantalla de inicio se detiene mientras suena.
- **Oscurecer** (de 0 a 80 %, 25 % por defecto) oscurece el vídeo. **Viñeta** (de 0 a 100 %, desactivada por defecto) oscurece sus bordes.
- **Tipo de fondo:** **Vídeo** o **Zoom en los fondos de los juegos**. Con el zoom no se reproduce ningún vídeo: cuando resaltas un icono en la pantalla de inicio, su imagen de fondo (también una puesta por Home Screen Manager) se acerca y se aleja lentamente, una y otra vez. Un icono sin imagen de fondo no hace zoom. **Profundidad del zoom** (de 5 a 30 %, 10 % por defecto) y **Velocidad del zoom** (de 1, la más lenta, a 10, la más rápida, 8 por defecto) están en las propiedades del fondo y cambian al instante mientras el zoom funciona. Los usuarios, el retraso de inicio, las dos opciones de ocultar, oscurecer y viñeta también sirven para el zoom.
- **Efecto Ken Burns** es un tercer tipo de fondo: el mismo zoom, y además la imagen se mueve en una dirección al azar para cada icono resaltado, nunca tanto que se vea su borde. **Distancia de desplazamiento** (de 50 a 100 %, 50 % por defecto) indica cuánto se desplaza; **Velocidad del movimiento** indica la velocidad del desplazamiento y del zoom (es la velocidad del zoom); la profundidad del zoom se comparte con el zoom.
- **Tu propio fondo para el zoom y Ken Burns:** con **Usar este efecto en los fondos de tus juegos y aplicaciones** el efecto se aplica a la imagen del icono resaltado; con **Usar este efecto en tus propios fondos subidos** se aplica a una imagen tuya, sea cual sea el icono resaltado, y empieza enseguida (sin cambiar de icono). Añade hasta 20 fondos con **Elegir de la unidad USB de la PS5** o **Buscar en este dispositivo** (recortados a 16:9 como en los fondos en bloque, guardados a tamaño completo); cada usuario puede tener el suyo, o marca **Usar un fondo al azar cada**: en cada inicio de Home Screen Manager y cada Aplicar, o, con un tiempo elegido (de 5 a 120 minutos), también en el siguiente inicio o cierre de un juego o apertura de una carpeta cuando ese tiempo haya pasado. **Usar el original** vuelve a poner el efecto en los fondos de tus juegos y aplicaciones; tus fondos se quedan en la lista (cada uno se quita con su ×).
- **Un efecto al azar cada:** elige uno de los efectos (Ken Burns, vídeo, zoom) en cada inicio de Home Screen Manager y en cada Aplicar, cada uno una vez antes de una nueva ronda y nunca el mismo dos veces seguidas. Con un tiempo elegido (5 a 120 minutos), el siguiente inicio de juego, cierre de juego o apertura de carpeta después de ese tiempo trae otro efecto. Con el fondo al azar activado, un efecto nuevo también trae un fondo nuevo, y su tiempo empieza de nuevo.
- **Propiedades del fondo** (sonido del vídeo, oscurecer y viñeta) cambian al instante mientras se reproduce el vídeo y se guardan solas, sin ningún botón. Mientras no se reproduce ningún vídeo, no se pueden mover.
- **Aplicar y activar el fondo** activa el fondo animado, o pasa los ajustes cambiados al que está en ejecución sin reiniciar la pantalla de inicio. **Desactivar el fondo** lo detiene y reinicia la pantalla de inicio una vez. Todos los ajustes se quedan, así que **Aplicar y activar el fondo** lo vuelve a activar tal como estaba.
- **Seguridad.** Funciona dentro de la pantalla de inicio, lo que lo convierte en la parte más arriesgada de Home Screen Manager. Si la pantalla de inicio falla dos veces justo después de que se una a ella, se detiene definitivamente y recibes una notificación. Si el LiveShell real ya se está ejecutando, Home Screen Manager no inicia el suyo y el menú lo dice. Su propio registro detallado es `/data/homescreenmanager/animated_backgrounds/liveshell.log`. El registro de Home Screen Manager solo recibe unas pocas líneas.

<a name="ps-store-ps-and-welcome-hub-tiles"></a>
## Iconos de PS Store, PS+ y Centro de bienvenida

En la sección **Iconos de PS Store, PS+ y Centro de bienvenida**, los iconos de PlayStation Store, PlayStation Plus y Centro de bienvenida pueden abrir otra cosa: un enlace de la lista, uno que escribas (una página web o un enlace de consola), o **Abrir cualquier aplicación o juego instalado en tu consola**, que lista lo instalado para que el icono abra el que elijas. Una aplicación que solo abre una página web (PS4Mount o ShadowMount+, por ejemplo) se abre en su propia dirección. El icono toma el nombre de lo que abre, y el menú muestra **Se abre como …** con ese nombre. Pulsa **Aplicar** para aplicarlo; la pantalla de inicio se actualiza sola. En Carpetas e iconos, estos tres iconos solo permiten cambiar su imagen y su fondo: el nombre viene de esta sección y no se pueden mover a otra pestaña. Un icono redirigido aparece con su propio nombre y lo que abre, por ejemplo "PlayStation Plus (abre Trophies)".

- **Usar también su imagen** (junto a la lista de aplicaciones y juegos) pone también la imagen de esa aplicación o juego en el icono. La imagen se escribe en el archivo de imagen propio del icono, como lo reemplazarías a mano, así que la consola no puede volver a poner su propia imagen durante una instalación. La imagen propia del icono se guarda y vuelve cuando el icono abre otra cosa o recupera su propio enlace.
- **Limpiar el fondo de PlayStation Store**, **Limpiar el fondo de PlayStation Plus** y **Limpiar el fondo del Centro de bienvenida**: cada icono tiene su propia casilla, que quita el mensaje de inicio de sesión y el botón de iniciar sesión de la pantalla detrás de ese icono. Solo funciona junto con un enlace: elige un enlace, marca la casilla y pulsa **Aplicar**. Desmárcala y pulsa **Aplicar** para desactivarlo.
- **Mostrar este icono en la pantalla de inicio** (PlayStation Plus y Bienvenida): una consola que nunca inició sesión en PlayStation Network mantiene ocultos estos dos iconos. El icono solo se muestra junto con un enlace (Bienvenida: o con los widgets, ver abajo): elegir un enlace marca la casilla sola, y volver a ningún enlace la desmarca. **Aplicar** muestra entonces el icono con su enlace para cada usuario para el que la consola lo tiene. Nunca se añade un icono. Cuando cada usuario ya tiene el icono de la propia consola, no hay casilla y el icono funciona como el de la Store. Para quitar un icono mostrado, pulsa **Usar el original**, que lo devuelve todo. Un icono mostrado está en Carpetas e iconos, el editor y Fondos como los demás, sin botón **Ocultar**. Cuando la consola no tiene enlace de inicio para el icono, la sección solo dice **Este icono no se puede mostrar en tu consola** (con **Usar el original** si Home Screen Manager lo mostró antes).
- **Bienvenida** se puede usar de una de dos maneras, no las dos: el cuadro **Redirigir el icono** (un enlace y la limpieza, como arriba) o el cuadro **Widgets del Centro de bienvenida (FW 10.00 o superior)** con **Mostrar los widgets del Centro de bienvenida**, que muestra el icono con el contenido propio del Centro de bienvenida. Elegir un enlace atenúa el cuadro de los widgets, y marcar los widgets atenúa el cuadro de redirección. Los widgets necesitan un usuario activado y con la sesión iniciada (real o falsa, ver Activación de la cuenta sin conexión); hasta entonces el cuadro está atenuado. Un solo **Aplicar** y un solo **Usar el original** sirven para los dos cuadros. Mientras los widgets están activados, también se escriben los valores que escribe el [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator), y los valores propios del icono vuelven cuando están desactivados. Si la consola cambia algo de esto, Home Screen Manager lo vuelve a escribir y el registro lo dice.

La primera vez que se cambia un icono, se guarda lo que tenía, y **Usar el original** (o Deshacer todo) devuelve el enlace, el nombre, la imagen y la limpieza, aunque el icono no tuviera ningún enlace. Si la consola volvió a escribir su propio enlace mientras Home Screen Manager no estaba en marcha, Home Screen Manager vuelve a poner el tuyo en el siguiente inicio. Esto cambia la propia base de datos de la consola: si un icono deja de abrirse, usa el original. La idea viene de [JailbreakStore]by maj0r (licencia MIT).

<a name="offline-account-activation"></a>
## Activación de la cuenta sin conexión

En los **Ajustes avanzados**, **Activación de la cuenta sin conexión** tiene un cuadro por usuario, con la foto de perfil del usuario (o la primera letra del nombre) y el nombre:

- **Activar la cuenta**: al marcarla aparece **ID de cuenta:** con el ID que se escribirá: el propio del usuario si tiene uno, o si no uno hecho a partir del nombre del usuario, como lo hace [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr). Se puede cambiar (16 caracteres, 0-9 y a-f). **Activar** escribe tres valores en el registro de la consola (el número de cuenta, el tipo y los indicadores). Algunos juegos y aplicaciones tratan entonces al usuario como un perfil activado. Una vez activa, el cuadro muestra **Cuenta activa** con una marca amarilla, el ID se atenúa y el botón pasa a ser **Desactivar**, que devuelve los valores propios del usuario. Un usuario que activó la propia consola se muestra como activo y no se toca.
- **Inicio de sesión falso** hace lo que hace el inicio de sesión falso de ProsperoMgr, pero solo en los valores propios de ese usuario: los valores de inicio de sesión en el registro y los dos archivos `config.dat` y `np/auth.dat` en la carpeta del usuario. Necesita la cuenta activada, y después hay que reiniciar la consola. Con la sesión iniciada, el cuadro muestra **Sesión iniciada** y el botón pasa a ser **Deshacer el inicio de sesión falso**, que lo devuelve todo. Mientras el usuario tiene un inicio de sesión falso, **Desactivar** está atenuado. Funciona con cualquier cuenta activa, también con una activada fuera de Home Screen Manager.
- Una ventana dice lo que se hizo, y **Deshacer todo lo que he cambiado** también retira cada activación e inicio de sesión falso.

Activar una cuenta de usuario cambia el ID de cuenta, y las partidas guardadas, sobre todo las de PS4, podrían quedar inservibles con el nuevo ID. Desactivar vuelve a poner el ID original, o una herramienta de partidas guardadas puede reescribirlas con el nuevo ID.

<a name="home-screen-music"></a>
## Música de la pantalla de inicio

Reproduce tu propia canción en la pantalla de inicio. En la sección **Música de la pantalla de inicio**, elige una canción WAV o MP3 de una unidad USB o sube una desde el dispositivo que estés usando (hasta 100 MB). Home Screen Manager la convierte él mismo al formato de música de la consola (ATRAC9), así que no necesitas crear un archivo `.at9`:

- la sonoridad se iguala automáticamente a la música propia de la consola, y un control de **volumen** (de unos -12 dB a +12 dB, 0 por defecto) la mueve desde ahí. Cambiar el volumen implica volver a convertir la canción;
- las canciones de más de 5 minutos se cortan a los 5 minutos y luego la música se repite (el límite es un número, `MUSIC_MAX_SECONDS`, en `src/audioin.h`);
- las canciones mono y estéreo se usan tal cual; una canción con más canales se mezcla a estéreo (los demás altavoces quedan en silencio);
- los extremos se suavizan brevemente para que la repetición no haga clic, un reproductor de **Vista previa** reproduce la canción elegida en el menú (si el navegador puede reproducirla), y el menú muestra el nombre, la duración, si se cortó y el nivel elegido, con una barra de progreso y un botón **Cancelar**;
- el resultado se vuelve a decodificar y se compara con la canción antes de sustituir nada; si la comprobación falla, la consola entra en reposo durante la tarea o se cancela, el archivo de la consola se queda como estaba.

Solo se toca `/system_ex/vsh_asset/bgm_home.at9`, ninguna otra música ni sonido. La primera vez, el archivo de la consola se copia a `/data/homescreenmanager/music`, y **Usar la música original** (y **Deshacer todo lo que he cambiado**) lo devuelve byte a byte. Si otra cosa cambió el archivo mientras tanto (una actualización del firmware, otra herramienta), se deja como está y el menú te lo dice. Si otra herramienta, como Prospero Themes, cambió antes la música, el "original" que guarda HSM es el archivo de esa herramienta; HSM no puede saberlo. La música nueva puede sonar solo después de reiniciar la pantalla de inicio o la consola. Un juego o aplicación con música propia reproduce esa música cuando lo resaltas; la música de la pantalla de inicio solo suena en iconos sin música propia (es el comportamiento de la consola y no tiene ajuste). Probado en el firmware 13.60; otras versiones pueden variar.

<a name="system-font"></a>
## Fuente del sistema

Cambia la fuente con la que toda la consola dibuja sus textos, desde la sección *Fuente del sistema* del menú.

- **Fuentes incluidas.** Se incluyen diez fuentes: Copperplate Gothic Bold, Black Ops One, Batman Forever Alternate, Mortal Kombat 4, Angry Birds, Shojumaru, Firecat, Distant Galaxy, God of War y Homoarakhn. Están ordenadas de la A a la Z, y cada una se muestra con su propio tipo de letra.
- **Fuentes de la consola.** Sony System Font Italic y Sony System Font Typewriter aparecen en la misma lista cuando todos sus archivos están en la consola.
- **Tu propia fuente.** Añade un archivo `.ttf` u `.otf` eligiéndolo de una unidad USB de la PS5 o subiéndolo desde este dispositivo (la subida está oculta en el navegador de la PS5). *Descargar una colección de fuentes* obtiene [font_collection.zip](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/assets/font_collection.zip) del repositorio de HSM en GitHub. Tus propias fuentes se quedan en la lista hasta que las quites.
- **Usar una fuente.** Elige una fuente y pulsa *Usar esta fuente*. La fuente en uso se resalta en dorado con "En uso ahora". La pantalla de inicio se actualiza sola después, o espera si "Hacer varios cambios antes de actualizar manualmente la pantalla de inicio" está activado.
- **Volver atrás.** *Usar la fuente original* devuelve las fuentes propias de la consola. *Deshacer todo lo que he cambiado* también lo hace.
- **Seguridad.**
  - Antes del primer cambio, HSM copia las cuatro fuentes propias de la consola (SST-Light, -Roman, -Medium, -Bold) y nunca sobrescribe esas copias.
  - Los cuatro archivos nuevos se escriben por completo con nombres temporales y solo se renombran en su sitio cuando todos están completos, así que una escritura fallida no cambia nada.
  - La unidad de las fuentes solo es escribible en ese momento.
  - Después de un cambio, HSM vigila la pantalla de inicio durante 30 segundos. Si se reinicia una y otra vez o no vuelve, las fuentes originales se devuelven automáticamente y el menú dice por qué.
  - Si una actualización del sistema ya restauró las fuentes originales, las copias más antiguas no se ponen encima.
- **Límites.** Las fuentes incluidas solo se probaron en una consola en inglés. Una fuente sin los caracteres que necesita tu idioma puede dejar caracteres sin mostrar o no mostrar ningún texto; *Usar la fuente original* lo arregla. Los archivos de fuente pueden ocupar hasta 6 MB.
- **Licencias.** Solo Black Ops One y Shojumaru (SIL Open Font License 1.1) y Firecat (dominio público) son claramente libres. Lo que dice cada archivo está en `third_party/fonts/NOTICE.txt`.

<a name="profile-pictures"></a>
## Fotos de perfil

La sección **Fotos de perfil** cambia la imagen de cualquier usuario de la consola. Elige el usuario, escoge una imagen (súbela o tómala de una unidad USB), recórtala en cuadrado y guarda. Home Screen Manager escribe los cuatro archivos `avatar` que la consola guarda para la imagen (de `avatar64.dds` a `avatar440.dds`) en la carpeta de ese usuario en `/system_data/priv/cache/profile/`, y un `online.json` con el nombre de usuario si no hay ninguno (los demás archivos de imagen de esa carpeta solo se guardan como copia y los devuelve **Usar el original**, nunca se cambian). Los archivos propios de la consola se guardan la primera vez; **Usar el original** los devuelve exactamente, y **Deshacer todo** lo hace para cada usuario. La consola muestra la nueva imagen cuando vuelve la pantalla de inicio (el botón PlayStation en un juego, al cerrar un juego); una actualización o un reinicio también lo hacen. A un usuario con sesión iniciada en PSN, la consola puede volver a sobrescribirle la imagen.

**Lista de varias fotos de perfil.** La parte de abajo de la sección **Fotos de perfil** (**Lista de varias fotos de perfil**, con la misma disposición que la imagen única de arriba) sirve para esto: **Añadir a la lista** reúne hasta 12 imágenes para un usuario (una imagen recortada va a la lista enseguida; la × quita una). Pulsa **Usar esta lista** y, con dos o más imágenes en la lista, Home Screen Manager elige una al azar enseguida y a partir de entonces escribe en silencio otra (elegida al azar: cada imagen de la lista sale una vez antes de que se repita ninguna) cuando se inicia Home Screen Manager y cuando se inicia un juego. La consola muestra la nueva imagen cuando vuelve la pantalla de inicio: el botón PlayStation en el juego, o al cerrarlo. No hace falta reiniciar. **Dejar de usar esta lista y usar la foto original** (o **Usar la foto original** arriba) lo desactiva, devuelve la imagen propia de la consola y conserva la lista.

<a name="clean-up-game-names"></a>
## Limpiar nombres de juegos

Abre **Limpiar nombres de juegos** para ordenar muchos nombres de una vez. Marca las reglas que quieras: quitar &trade;, &reg; y &copy;, quitar etiquetas de plataforma como (PS4) y (PS5), limpiar espacios y **Corregir mayúsculas**. Añade tus propias palabras y frases para quitar, como "Remastered", en cualquier idioma, o añade una de las sugerencias con un toque.

**Corregir mayúsculas** cambia los nombres que están todo en mayúsculas o todo en minúsculas, así GOD OF WAR pasa a ser God of War. En un nombre que tiene ambas, solo corrige las palabras de cuatro o más mayúsculas (RESIDENT EVIL requiem pasa a ser Resident Evil Requiem); las palabras en mayúsculas más cortas como GTA o NBA no se tocan. Las palabras pequeñas (a, an, and, as, at, but, by, for, in, nor, of, on, or, the, to, up, vs) se quedan en minúsculas, salvo como primera o última palabra o justo después de dos puntos o un guion. Los números romanos se quedan en mayúsculas, y las palabras con cifras se quedan como están escritas. Está desactivado hasta que lo marques. En **Mantener el nombre tal como es** listas las palabras que deben conservar las mayúsculas que escribas, como FIFA, NBA o inFAMOUS (las sugerencias están a un toque, y puedes escribir las tuyas); la grafía de tu lista manda. La lista muestra cada nombre que cambiaría, el viejo junto al nuevo, con **Seleccionar todo** y **No seleccionar nada**. Si dos juegos acabaran con el mismo nombre, recibes un aviso y no se marcan. Los nombres que quedarían vacíos o con más de 64 caracteres se omiten.

**Nombres que has cambiado** lista cada juego cuyo nombre está cambiado, con el original, una etiqueta que dice si el cambio lo hizo la limpieza o tú (a mano) y un botón **Usar el original** en cada uno (ese siempre vuelve al nombre propio de la consola). En la vista previa, un juego que renombraste a mano antes muestra "Renombrado a mano antes", y sigue marcado para que puedas desmarcarlo.

**Usar los nombres originales** solo deshace lo que cambió la limpieza. Si la limpieza había ordenado un nombre que pusiste a mano, recuperas tu propio nombre. Marca **También los nombres que cambié a mano** junto al botón para devolver todos los nombres al original. Una línea debajo del botón dice cuántos nombres devolverá. Antes se hace una copia de la base de datos, y la pantalla de inicio se reinicia sola cuando se guardan los nombres.

Los nombres, imágenes y fondos personalizados se mantienen: cuando la PS5 vuelve a escribir el nombre propio de un juego (lo hace al iniciar el juego), Home Screen Manager vuelve a poner el tuyo en un momento.

<a name="start-up-options"></a>
## Opciones de inicio

Las **Opciones de inicio** deciden qué hace Home Screen Manager al iniciarse: si el menú se abre en el navegador de la PS5 o si solo funciona en segundo plano. Elige una de tres opciones. El menú muestra una breve explicación debajo de la que hayas elegido.

| Opción | Qué pasa |
|---|---|
| **Abrir el menú** | El menú se abre en el navegador de la PS5 cada vez que se inicia Home Screen Manager. |
| **Silencioso al iniciarse por Autoload** | El primer inicio después de encender la PS5 (iniciado por Autoload) se ejecuta en silencio en segundo plano. Volver a iniciar Home Screen Manager desde Payload Manager, o desde su icono, abre el menú. |
| **No abrir nunca el menú** | Home Screen Manager siempre funciona en silencio. Abre el menú desde un móvil o PC en `http://<PS5-IP>:9797`, o en el navegador de la PS5 en `http://127.0.0.1:9797`. |

Debajo de las tres opciones, la casilla **No mostrar la notificación al iniciarse Home Screen Manager** desactiva el mensaje "Home Screen Manager en ejecución" que la PS5 muestra en cada inicio, también en el inicio con el jailbreak. Los demás mensajes (como un aviso de actualización) no se ven afectados.

**Silencioso al iniciarse por Autoload** es la mejor opción si Home Screen Manager está en tu lista de Autoload. Tus carpetas, iconos ocultos, nombres e imágenes se aplican en cada inicio de todos modos, así que la consola no necesita abrir un navegador cada vez que se enciende.

<a name="export--import"></a>
## Exportar e importar

Abre **Exportar e importar** en el menú para guardar en un solo archivo todo lo que gestiona Home Screen Manager: tus carpetas (con sus imágenes y fondos), los iconos que ocultaste, los nombres, imágenes y fondos personalizados, el orden de la pantalla de inicio y los ajustes. Tus juegos no están incluidos.

- **Exportar a una unidad USB** escribe `HomeScreenManager-backup-<fecha>.zip` en la raíz de una unidad. **Descargar en este móvil o PC** guarda el mismo archivo ahí.
- **Importar** lee una copia de seguridad desde una unidad USB o desde tu móvil o PC, muestra lo que contiene y solo cambia algo después de que lo confirmes. Las carpetas se añaden junto a las que tienes, se restauran los iconos ocultos y los nombres, imágenes y fondos personalizados, y tu orden y ajustes guardados se sustituyen por los de la copia. Los juegos que no están instalados se omiten.
- Crear carpetas usa el instalador de la consola, así que una importación puede tardar hasta unos 10 minutos según tu firmware. El menú muestra un contador y en qué carpeta va, y la pantalla de inicio se actualiza sola al final.

<a name="playstation-5-app"></a>
## Aplicación de PlayStation 5

La carpeta `ps5app/` contiene una pequeña aplicación de PS5 (title ID PPSA97979) que inicia Home Screen Manager y abre su menú, para que tenga su propio icono en la pantalla de inicio. Es un paquete de código fuente: compílalo en Linux o WSL con `ps5app/build.sh` (consulta `ps5app/README.txt`). Para actualizar la aplicación, compila e instala una nueva versión.

<a name="names-pictures-and-backgrounds"></a>
## Nombres, imágenes y fondos

Pulsa **Editar** junto a cualquier juego, aplicación o icono del sistema:

- **Nombre:** escribe un nombre nuevo, hasta 64 caracteres.
- **Imagen:** elige una imagen. Marca **Mantener transparentes las partes transparentes** para conservar las zonas transparentes de un PNG. Si no, reciben un fondo oscuro.
- **Fondo:** elige una imagen ancha. Home Screen Manager la guarda con el mismo tamaño y formato que el fondo propio del juego, para que la pantalla de inicio la lea igual. Guardar tarda hasta 10 segundos.

Cada parte tiene un botón **Usar el original**. Los archivos propios del juego nunca se tocan: Home Screen Manager solo cambia lo que muestra la pantalla de inicio, y guarda cada original primero.

<details>
<summary><b>Guía de imágenes</b></summary>

<br>

**De dónde vienen las imágenes.** Home Screen Manager copia la imagen que usa, así que puedes desconectar la unidad después.

- **Unidad USB:** pon las imágenes en cualquier lugar de la unidad (hasta cuatro carpetas de profundidad) y pulsa **Elegir de la unidad USB de la PS5**. También aparecen las capturas de pantalla de la PS5.
- **Móvil o PC:** abre el menú en `http://<PS5-IP>:9797` y usa el selector de archivos.
- **FTP:** pon las imágenes en `/data/homescreenmanager/pictures`.

| | |
|---|---|
| Formatos | PNG, JPG, BMP, GIF, TGA (hasta 32 MB). Convierte antes HEIC y WebP a JPG. |
| Iconos | Cuadrados, 512&times;512 o más. Otras formas se recortan desde el centro. |
| Fondos | Anchos, 16:9, idealmente 3840&times;2160. Otras formas se recortan desde el centro. |
| Fotos del móvil | Se enderezan automáticamente. |
| GIF | Se usa el primer fotograma. Los iconos de la pantalla de inicio no pueden reproducir animaciones. |

</details>

<a name="rearrange-tiles-and-folders"></a>
## Reorganizar iconos y carpetas

La PS5 ordena cada pestaña por lo jugado más recientemente y no permite reordenar a mano. La lista de la pantalla de inicio muestra tus iconos en ese mismo orden y te deja poner el tuyo.

1. Usa las flechas **▲ / ▼** de un icono para moverlo antes o después en su pestaña (los iconos ocultos se quedan en gris al final).
2. Pulsa **Guardar orden** y luego **Actualizar la pantalla de inicio ahora**.
3. **Orden automático** vuelve al orden por uso reciente de la PS5.

Como la PS5 vuelve a ordenar por uso reciente, Home Screen Manager vuelve a aplicar tu orden cada vez que se ejecuta, así que **añádelo a Autoload** para conservarlo. Todo se guarda y se puede deshacer por completo.

<a name="keep-folders-first"></a>
## Mantener las carpetas primero

Activa **Mantener las carpetas primero** (en las **Opciones de carpetas e iconos**) y tus carpetas se quedan en los primeros puestos de su pestaña, delante de todos los juegos y aplicaciones, aunque juegues a otra cosa. Las carpetas siguen reordenándose entre ellas: la que abres pasa al principio de las carpetas (si también tienes un orden guardado, pasa al principio un momento después, cuando Home Screen Manager vuelve a mirar). Un juego en marcha se queda delante de las carpetas hasta que lo cierres. Un juego oculto (por ejemplo, uno dentro de una carpeta) también sigue a la vista mientras se ejecuta, para que puedas cerrarlo desde la fila de inicio, y se vuelve a ocultar al cerrarlo (**Mostrar un juego en ejecución** en las **Opciones de ocultación de iconos** lo desactiva). Home Screen Manager mantiene esto mientras se ejecuta, así que **añádelo a Autoload**. Desactívalo y vuelve el orden propio de la PS5. Pulsa **Actualizar la pantalla de inicio ahora** (o abre y cierra cualquier juego) para ver un cambio.

**Otras aplicaciones que cambian la pantalla de inicio.** Aplicaciones como PS4 Mount o ShadowMountPlus vuelven a registrar juegos, y la consola reorganiza entonces los iconos mientras trabajan: pueden aparecer carpetas en la pestaña Multimedia y juegos ocultos durante un momento. Home Screen Manager espera a que la otra aplicación termine (un icono de carpeta que falta solo se reinstala después de faltar 45 segundos y con la base de datos de la pantalla de inicio tranquila durante 30 segundos), y luego lo vuelve a poner todo en su sitio solo. No reinicia la pantalla de inicio, así que abre y cierra cualquier juego o carpeta para redibujarla antes.

<a name="renamed-from-home-hider"></a>
## Antes Home Hider

Este proyecto se llamaba **Home Hider**. La primera vez que se inicia la versión renombrada, mueve su carpeta de datos de `/data/homehider` a `/data/homescreenmanager`: copia todo (ajustes, copia de seguridad original de la base de datos, imágenes, registro), comprueba cada archivo y solo entonces quita la carpeta antigua. Si algo sale mal, sigue funcionando con la carpeta antigua y lo dice en el registro. Tus carpetas, iconos ocultos y la configuración de actualización siguen funcionando. Los id de tus iconos de carpeta (`HHFD…`) y los nombres de código internos no cambiaron. Una entrada de Payload Manager o Autoload que todavía dice `HomeHider.elf` sigue funcionando y se actualiza en su sitio.

<a name="updating"></a>
## Actualizar

Home Screen Manager no se actualiza solo. **Ajustes de actualización** en el menú puede consultar GitHub (al abrir esa sección, y al iniciarse si el interruptor de inicio está activado) y muestra un aviso cuando hay una versión más nueva. Para actualizar, descarga la nueva versión de GitHub y cárgala como cargaste la primera (Payload Manager, o la aplicación de `ps5app/`).

<a name="undo"></a>
## Deshacer

| Para deshacer | Haz esto |
|---|---|
| Un icono | **Mostrar**, o **Editar > Usar el original…** |
| Todo lo que ocultaste | **Ajustes avanzados > Mostrar todo lo que oculté** |
| Todo lo que cambió Home Screen Manager | **Ajustes avanzados > Deshacer todo lo que he cambiado**. Deshace carpetas, iconos movidos, orden, iconos ocultos, imágenes, fondos y nombres, y deja el resto de la base de datos como está |
| Toda la base de datos (último recurso) | **Ajustes avanzados > Restaurar la copia de seguridad original**, y luego reinicia la PS5. Los juegos borrados desde la copia pueden volver como iconos en blanco que solo quita Modo seguro > Reconstruir base de datos |
| Sin el jailbreak | Modo seguro > **Reconstruir base de datos** |

La copia de la base de datos de la pantalla de inicio de la primera ejecución se guarda en `/data/homescreenmanager/backup/app.db.original`.

<details>
<summary><b>Solución de problemas</b></summary>

<br>

| Problema | Solución |
|---|---|
| Un cambio no se ve | Lo oculto y las carpetas: abre y cierra cualquier juego, o reinicia. Nombres, imágenes y fondos: **Actualizar la pantalla de inicio ahora**. |
| Una carpeta muestra "no se puede conectar" | Home Screen Manager no está en marcha. Inícialo, o añádelo a Autoload. |
| Una aplicación web en una carpeta muestra "no se puede conectar" | El payload que hay detrás (por ejemplo, Payload Manager) no está en marcha. |
| El menú se abre con Autoload | **Opciones de inicio > Silencioso al iniciarse por Autoload**. |
| "Elegir de la unidad USB de la PS5" no encuentra nada | Usa exFAT o FAT32, deja las imágenes a un máximo de cuatro carpetas de la raíz y pulsa **Actualizar**. |
| Un fondo "todavía no se puede escribir" | Ese juego usa un formato de textura poco habitual. |
| "El puerto 9797 está ocupado" | Reinicia la PS5 y vuelve a iniciar Home Screen Manager. |
| Cualquier otra cosa | **Ajustes avanzados > Diagnóstico** muestra un registro de cada paso y listas de los iconos y carpetas que no son juegos, y **Descargar el registro** lo guarda como archivo de texto. Inclúyelo cuando abras una incidencia. |

</details>

<details>
<summary><b>Preguntas</b></summary>

<br>

**¿Borra algo?** No. Los juegos ocultos siguen instalados, y cada valor original se guarda para poder volver a ponerlo.

**¿Se mantienen los cambios sin el jailbreak?** Sí. Solo una actualización del sistema o Reconstruir base de datos puede deshacerlos, y Home Screen Manager los vuelve a poner la próxima vez que se ejecute.

**¿Pueden animarse los GIF o los fondos?** No. Las imágenes de los iconos y los fondos son imágenes fijas.

**¿Por qué no se pueden ocultar la Biblioteca de juegos y la Biblioteca de aplicaciones?** La pantalla de inicio añade esos dos iconos por sí misma.

**¿Puedo usarlo desde el móvil?** Sí. Abre `http://<PS5-IP>:9797` en cualquier dispositivo de la misma red.

</details>

<a name="building-from-source"></a>
## Compilar desde el código fuente

Consulta [BUILDING.md](../BUILDING.md) (en inglés). Explica la compilación para PS5, el conjunto de pruebas de escritorio (`make test`) y cómo funcionan los cambios en la pantalla de inicio.

<a name="credits"></a>
## Créditos

- [HomeHider](https://github.com/Euphoric-Dev/HomeHider) de Euphoric-Dev: desarrollador del HomeHider original en el que se basa este proyecto
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) de John Törnblom
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) de itsPLK
- Investigación de la pantalla de inicio: [PS5-TabShifter](https://github.com/xvvulcanvx/PS5-TabShifter), [psgfx](https://github.com/elripalda/psgfx), [PS5 Art Swap](https://github.com/griches/PS5_ArtSwap) y la [PS5 Developer Wiki](https://www.psdevwiki.com/ps5/Title_ID)
- [SQLite](https://sqlite.org) y [stb](https://github.com/nothings/stb) (dominio público)
- Música de la pantalla de inicio: el codificador ATRAC9 es una versión en C del de [Prospero Themes](https://github.com/Darkatek7/ProsperoThemes) de Darkatek7 (GPL-3.0-or-later), que a su vez es una versión del codificador de [Blaze414](https://github.com/Blaze414/ps5-theme) (GPL-3.0-or-later), que se basa en [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) de Alex Barney (MIT). Los archivos MP3 se leen con [minimp3](https://github.com/lieff/minimp3) de Lieff (CC0)
- [JailbreakStore](https://github.com/notmaj0r/JailbreakStore) (MIT) y [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) (GPL-3.0) de notmaj0r
- [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) de ghost1372 (MIT) por los valores del icono de Bienvenida
- Fondos animados: [LiveShell](https://github.com/ZiZc3/LiveShell) de ZiZc3 (GPL-3.0), construido con partes de [OnionHEN](https://github.com/aydencharles/onionHEN) (GPL-3.0)
- [PS5 Custom Tool Manager](https://github.com/NikoBellikJR31/PS5-Custom-Tool-Manager-) de NikoBellikJR31 por mostrar que la unidad de las fuentes se puede cambiar
- [PS3 Ultimate Toolbox](https://github.com/DeViL303/PS3_Ultimate_Toolbox) de DeViL303 por la colección de fuentes

<a name="license"></a>
## Licencia

Copyright © 2026 lazyboy6791. Home Screen Manager es una versión modificada de [HomeHider](https://github.com/Euphoric-Dev/HomeHider) de Euphoric-Dev (GPL-3.0), cambiada y renombrada en 2026.

Home Screen Manager es software libre bajo la **GNU General Public License v3.0** (consulta [LICENSE](../LICENSE)).

<div align="center">
<sub>Úsalo bajo tu propia responsabilidad. Home Screen Manager solo cambia la disposición de la pantalla de inicio, guarda copias de seguridad y puede deshacer todo lo que hace.</sub>
</div>
