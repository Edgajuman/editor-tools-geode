# Validación antes de compilar y publicar

Objetivo: Geode 6.1 y Geometry Dash 2.2091 en Windows. La actualización todavía requiere compilación y pruebas en el juego.

1. En un nivel de prueba, compara la barra naranja con la guía musical a través de cambios de velocidad, Reverse, Rotate Gameplay, TimeWarp y varios canales de triggers. Prueba Pause/Reanudar, busca un punto anterior y pulsa Stop varias veces. Move, Rotate, shaders y cambios de color deben revertirse con el Stop nativo. Valida el recorrido también con el candado abierto y cerrado. Los triggers que necesitan pulsaciones reales no forman parte de la guía musical.
2. Coloca Start Pos normales, inactivos y con distinto orden/canal. Comprueba que cada botón pequeño arranque en el suyo sin alterar el Start Pos preferido para el play nativo. Mueve y elimina uno, y repite. Incluye un nivel con el arranque en pausa.
3. Abre el menú contextual pegado a los cuatro bordes, cambia su tamaño con «−/+» y redimensiona la ventana. Cambia por separado el fondo, icono y opacidad del botón principal y de un botón fijado; vuelve a entrar al editor y verifica que sigan guardados.
4. Asigna Alt+1 a una herramienta desde su engranaje y una tecla libre a Warp con clic derecho. Intenta usar un atajo de GD, uno registrado en Geode y uno ya asignado en Editor Tools. Verifica que reasignar solo ocurre al confirmarlo y que las flechas de desplazamiento conservan su comportamiento.
5. Optimiza una selección con dos colores cercanos, base/detalle distintos y brillos nativos. Comprueba el color en el original y en la copia con ambas rutas y con RGB/HSV. El comparador mide la base reconstruida; los brillos conservados se copian aparte y cuentan en el total de piezas. Comprueba que deshacer no borre el original.
6. En Trigger Rotate 3D → Prisma · Poses 3D, extruye una T y una forma con huecos. Edita X/Y/Z, guarda varias poses, cambia un vértice y asigna un canal existente a una cara. Arrastra en el monitor; Shift gira y Ctrl mueve en profundidad. Prueba exportación estática, animada y en bucle. Aplica un Move al grupo de malla y un Color al canal de la cara durante el playtest. El nivel exportado no necesita el editor de poses.

## Importador Blender (propuesta, no implementado)

- Primera beta: GLB local con una malla triangulada, sin texturas externas, animación de esqueleto ni materiales complejos. La escala y el eje vertical se convierten al importar. Cada vértice pasa al modelo editable del Prisma.
- La vista previa usa profundidad, pero el export es 2D: grupos para vértices compartidos, gradientes en Vertex Mode para caras, Move para cambiar vértices y una secuencia que ajusta visibilidad y orden de caras. Un grupo común permite desplazar la pieza proyectada completa.
- Antes de exportar: presupuesto visible de caras, grupos y triggers, simplificación de geometría, detección de caras degeneradas y salida transaccional con Deshacer. La oclusión de geometría que se cruza no se puede garantizar con solo ordenar caras por profundidad.
- Para empezar convienen muebles, accesorios y personajes low-poly estáticos. Texturas, transparencia con capas complejas, esqueletos y animaciones importadas serían etapas aparte.
