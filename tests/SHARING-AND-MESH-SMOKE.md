# Editor Tools 4.1.0 — pruebas en el editor

- **Mallas 3D (beta):** en Trigger Rotate 3D → Importar malla, probar un OBJ
  con MTL y caras de más de cuatro vértices, un GLB estático y un STL. También se
  admite extensión .3d si contiene uno de esos formatos. Probar un archivo de más
  de 8 MiB. En el lienzo, mover/rotar/escalar por eje, guardar dos poses en tramos
  alejados del nivel con + Pose o Ctrl+clic, arrastrar un marcador, bloquear
  otro y usar los tiradores de Curva. Probar una malla densa, usar Original/Ajustada/
  Ligera/Mínima y generar con Gradient y Move. El número de grupos, colores y
  gradientes disponibles depende del nivel. No se importan texturas ni rigs.
- **Compartir objetos:** seleccionar una estructura, los anchors y sus triggers
  de color y gradiente. Exportar desde el menú contextual o desde Compartir objetos.
  Abrir otro nivel, importar y colocar desde la pestaña nativa de Objetos
  personalizados. Verificar colocación, colores y activación; repetir con el mismo
  objeto en otra paleta. Los grupos conservan sus IDs nativos: evita IDs ocupados
  en el nivel destino y selecciona las dependencias que quieras exportar.
  Probar además con más de 1.000 objetos: la ficha muestra una miniatura ligera,
  pero coloca la estructura completa.
- **Memoria de capa:** dejar un nivel en capa 120 y otro en capa 20; verificar
  ambos al reabrirlos después de jugar y después de cerrar el juego. Repetir con
  la vista de todas las capas.
- **Apariencia y atajos:** cambiar Fondo y comprobar que no varía Icono. Probar
  color y opacidad de Borde en la ficha rápida y en Ajustes → Bordes. Asignar Alt+V
  a Warp y probarlo con un objeto seleccionado tanto en Build como en Edit. Seleccionar y deseleccionar un Start Pos
  y comprobar que el botón del mod sólo aparece para la selección.
