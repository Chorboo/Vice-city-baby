// Vista de escena: cámara libre, gizmos, contornos, modos de dibujo y bucle principal.
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { TransformControls } from 'three/addons/controls/TransformControls.js';
import { $, el, boton, icono, menu, menuBajo } from './ui.js';

const modos = ['Sombreado', 'Alambre', 'Sombreado y alambre', 'Normales', 'Sin luz'];

export function montarEscena(ed) {
  const { motor } = ed;
  const { escena, renderer, rejilla } = motor;
  const lienzo = renderer.domElement, caja = $('vista');
  const persp = new THREE.PerspectiveCamera(60, 1, 0.1, 2000);
  persp.position.set(10, 8, 14);
  const orto = new THREE.OrthographicCamera(-10, 10, 10, -10, -500, 2000);
  let camara = persp;
  persp.layers.enable(1); orto.layers.enable(1);   // marcadores de jugador y cámara
  const op = { modo: modos[0], luces: true, efectos: true, rejilla: true, gizmos: true, stats: false, dosD: false, colisiones: false };

  const orbita = new OrbitControls(camara, lienzo);
  orbita.target.set(0, 1, 0); orbita.update();
  const botonesBase = { LEFT: THREE.MOUSE.ROTATE, MIDDLE: THREE.MOUSE.PAN, RIGHT: null };
  orbita.mouseButtons = { ...botonesBase };

  // Lo auxiliar va en otra escena para que los modos de dibujo no le afecten
  const extra = new THREE.Scene();
  const gizmo = new TransformControls(camara, lienzo);
  const pivote = new THREE.Object3D();
  const contornos = new THREE.Group(), ayudas = new THREE.Group(), ejesLuz = new THREE.Group();
  extra.add(gizmo.getHelper(), pivote, contornos, ayudas, ejesLuz);
  const colisiones = new THREE.Group(), alambres = new WeakMap(), verde = new THREE.LineBasicMaterial({ color: 0x3dff7a, transparent: true, opacity: 0.5 });
  const cubo = new THREE.EdgesGeometry(new THREE.BoxGeometry(1, 1, 1));
  extra.add(colisiones);
  const lineaNaranja = new THREE.LineBasicMaterial({ color: 0xff7a1a, depthTest: false });
  const lineaAyuda = new THREE.LineBasicMaterial({ color: 0xffe27a, depthTest: false });
  const cruz = new THREE.EdgesGeometry(new THREE.OctahedronGeometry(0.3));

  const bordes = new Map();

  // ----- Gizmo para uno o varios objetos -----
  let inicio = null;
  function colocarPivote() {
    const lista = ed.sel.filter(o => !o.bloqueado);
    const usar = lista.length && !['mano'].includes(ed.herramienta) && !motor.jugando && ed.vistaCentro === 'escena';
    if (!usar) { gizmo.detach(); return; }
    const o = lista.at(-1);
    if (ed.pivote === 'centro' && lista.length > 1) {
      pivote.position.set(0, 0, 0);
      lista.forEach(x => pivote.position.add(x.malla.position));
      pivote.position.divideScalar(lista.length);
    } else pivote.position.copy(o.malla.position);
    pivote.rotation.set(...o.rot);
    pivote.scale.set(1, 1, 1);
    gizmo.attach(pivote);
  }
  gizmo.addEventListener('dragging-changed', e => {
    orbita.enabled = !e.value;
    motor.arrastrando = e.value;
    if (!e.value) ed.descendientes(ed.sel).forEach(o => motor.aplicarFisica(o));
    if (e.value) {
      const lista = ed.sel.filter(o => !o.bloqueado);
      const hijos = ed.descendientes(lista).filter(o => !lista.includes(o));
      pivote.updateMatrix();
      inicio = { pos: pivote.position.clone(), rot: pivote.quaternion.clone(),
        datos: [...lista, ...hijos].map(o => ({ o, pos: o.malla.position.clone(), rot: o.malla.quaternion.clone(), tam: [o.ancho, o.alto, o.fondo] })) };
    } else {
      inicio = null;
      ed.anotar({ translate: 'Mover', rotate: 'Rotar', scale: 'Escalar' }[gizmo.mode]);
      colocarPivote();
    }
  });
  gizmo.addEventListener('objectChange', () => {
    if (!inicio) return;
    const giro = pivote.quaternion.clone().multiply(inicio.rot.clone().invert());
    const escala = pivote.scale;
    for (const d of inicio.datos) {
      const rel = d.pos.clone().sub(inicio.pos).applyQuaternion(giro).multiply(escala);
      const p = pivote.position.clone().add(rel);
      const e = new THREE.Euler().setFromQuaternion(giro.clone().multiply(d.rot));
      Object.assign(d.o, { x: p.x, y: p.y, z: p.z, rot: [e.x, e.y, e.z] });
      if (gizmo.mode === 'scale') [d.o.ancho, d.o.alto, d.o.fondo] = d.tam.map((t, i) => Math.max(0.01, Math.abs(t * escala.getComponent(i))));
      motor.aplicarFisica(d.o);
      motor.aplicarAspecto(d.o);
    }
    ed.inspector.sincronizar();
  });

  function marcar() {
    const modo = { mover: 'translate', rotar: 'rotate', escalar: 'scale' }[ed.herramienta];
    if (modo) gizmo.setMode(modo);
    gizmo.setSpace(ed.espacio);
    const p = ed.prefs;
    gizmo.setTranslationSnap(p.iman ? p.paso : null);
    gizmo.setRotationSnap(p.iman ? p.angulo * Math.PI / 180 : null);
    gizmo.setScaleSnap(p.iman ? p.escala : null);
    orbita.mouseButtons.LEFT = ed.herramienta === 'mano' ? THREE.MOUSE.PAN : THREE.MOUSE.ROTATE;
    contornos.clear();
    for (const o of ed.sel) {
      if (!bordes.has(o.forma)) bordes.set(o.forma, new THREE.EdgesGeometry(o.malla.geometry, 25));
      const l = new THREE.LineSegments(bordes.get(o.forma), lineaNaranja);
      l.userData.objeto = o;
      l.matrixAutoUpdate = false;
      contornos.add(l);
    }
    colocarPivote();
    ayudaClave = '';
  }

  // ----- Iconos de objetos sin malla y alcance de luces y enemigos -----
  const circuloUnitario = new THREE.BufferGeometry().setFromPoints(Array.from({ length: 65 }, (_, i) =>
    new THREE.Vector3(Math.cos(i / 32 * Math.PI), 0, Math.sin(i / 32 * Math.PI))));
  let ayudaClave = '';
  function actualizarAyudas() {
    const verCol = op.colisiones || !!motor.ajustes.depuracion?.mostrarFisicas;
    const verGizmos = op.gizmos && (motor.ajustes.depuracion?.mostrarLuces !== false);
    const clave = [verCol, verGizmos, motor.objetos.length, ed.sel.map(o => `${o.uid}:${o.luz}:${o.alcanceLuz}:${o.comportamiento}:${o.alcance}`).join('|')].join('/');
    if (clave === ayudaClave && !motor.arrastrando) return;
    ayudaClave = clave;
    colisiones.clear();
    if (verCol) for (const o of motor.objetos) {
      if (!o.solido || !o.activo || o.forma === 'vacio' || motor.esFijo(o)) continue;
      const exacta = (o.malla.userData.cajas?.length ?? 0) > 0;
      if (!exacta) { const l = new THREE.LineSegments(cubo, verde); l.position.set(o.x, o.y, o.z); l.scale.set(o.ancho, o.alto, o.fondo); colisiones.add(l); continue; }
      o.malla.traverse(h => {
        if (!h.isMesh || (h === o.malla && o.modelo)) return;
        if (!alambres.has(h.geometry)) alambres.set(h.geometry, new THREE.WireframeGeometry(h.geometry));
        const l = new THREE.LineSegments(alambres.get(h.geometry), verde);
        l.matrixAutoUpdate = false; l.matrix.copy(h.matrixWorld); colisiones.add(l);
      });
    }
    const sinMalla = verGizmos ? motor.objetos.filter(o => o.forma === 'vacio' && o.activo && !o.oculto) : [];
    while (ayudas.children.length < sinMalla.length) ayudas.add(new THREE.LineSegments(cruz, lineaAyuda));
    ayudas.children.forEach((c, i) => { c.visible = !!sinMalla[i]; if (sinMalla[i]) c.position.copy(sinMalla[i].malla.position); });
    ejesLuz.clear();
    if (!verGizmos) return;
    for (const o of ed.sel) {
      const radio = o.luz ? o.alcanceLuz : o.comportamiento === 'enemigo' ? o.alcance : 0;
      if (!radio) continue;
      const l = new THREE.Line(circuloUnitario, lineaAyuda);
      l.position.copy(o.malla.position);
      l.scale.setScalar(radio);
      ejesLuz.add(l);
    }
  }

  // ----- Cámara -----
  function usarCamara(c) {
    if (c === camara) return;
    c.position.copy(camara.position); c.quaternion.copy(camara.quaternion);
    camara = c;
    orbita.object = c; gizmo.camera = c;
    redimensionar(); orbita.update();
    $('proyeccion').textContent = c === persp ? 'Perspectiva' : 'Isométrica';
  }
  function mirar(x, y, z) {
    const d = camara.position.distanceTo(orbita.target) || 15;
    camara.position.copy(orbita.target).add(new THREE.Vector3(x, y, z).normalize().multiplyScalar(d));
    orbita.update();
  }
  function alternarProyeccion() { usarCamara(camara === persp ? orto : persp); }
  function alternar2D() {
    op.dosD = !op.dosD;
    usarCamara(op.dosD ? orto : persp);
    orbita.enableRotate = !op.dosD;
    if (op.dosD) mirar(0, 1, 0.0001);
    else mirar(1, 0.7, 1.4);
    pintarBarra();
  }
  function encuadrar() {
    const lista = ed.sel.length ? ed.sel : motor.objetos;
    if (!lista.length) return;
    const b = new THREE.Box3();
    lista.forEach(o => b.expandByObject(o.malla));
    const c = b.getCenter(new THREE.Vector3()), r = Math.max(1.5, b.getSize(new THREE.Vector3()).length());
    const dir = camara.position.clone().sub(orbita.target).normalize();
    orbita.target.copy(c);
    camara.position.copy(c).add(dir.multiplyScalar(r * 1.8));
    orto.zoom = 15 / r; orto.updateProjectionMatrix();
    orbita.update();
  }

  // Vuelo libre con botón derecho y WASD
  const vuelo = new Set();
  let volando = null;
  lienzo.addEventListener('pointerdown', e => {
    document.activeElement?.blur();
    if (e.button !== 2 || motor.jugando) return;
    volando = { x: e.clientX, y: e.clientY, movido: false };
    lienzo.setPointerCapture(e.pointerId);
  });
  lienzo.addEventListener('pointermove', e => {
    if (!volando) return;
    if (Math.hypot(e.clientX - volando.x, e.clientY - volando.y) > 4) volando.movido = true;
    if (!volando.movido || op.dosD) return;
    const d = orbita.target.clone().sub(camara.position);
    const largo = d.length();
    const s = new THREE.Spherical().setFromVector3(d.normalize());
    s.theta -= e.movementX * 0.004;
    s.phi = THREE.MathUtils.clamp(s.phi + e.movementY * 0.004, 0.05, Math.PI - 0.05);
    orbita.target.copy(camara.position).add(new THREE.Vector3().setFromSpherical(s).multiplyScalar(largo));
    camara.lookAt(orbita.target);
  });
  const finVuelo = e => {
    if (!volando) return;
    const clic = !volando.movido && !vuelo.size;
    volando = null; vuelo.clear();
    if (clic && e.type === 'pointerup') {
      const o = bajoElCursor(e);
      if (o && !ed.sel.includes(o)) ed.seleccionar(o);
      menu(e.clientX, e.clientY, [['Duplicar', ed.duplicar], ['Borrar', ed.borrar], ['Copiar', ed.copiar], ['Pegar', ed.pegar], '-',
        ['Encuadrar', encuadrar, 'F'], ['Apoyar en el suelo', ed.alSuelo], ['Agrupar', ed.agrupar], ['Repetir en matriz...', ed.matriz], '-',
        ['Poner el jugador aquí', () => { const g = rayoDesde(e).intersectObjects(motor.objetos.filter(x => !motor.esFijo(x)).map(x => x.malla))[0]; if (g) ed.jugadorA(g.point); }],
        ['Crear aquí...', () => ed.menuCrear(e.clientX, e.clientY)]]);
    }
  };
  lienzo.addEventListener('pointerup', finVuelo);
  lienzo.addEventListener('pointercancel', finVuelo);
  lienzo.addEventListener('contextmenu', e => e.preventDefault());
  addEventListener('keydown', e => { if (volando) vuelo.add(e.code); });
  addEventListener('keyup', e => vuelo.delete(e.code));
  function volar(dt) {
    if (!volando || !vuelo.size) return;
    const k = c => vuelo.has(c) ? 1 : 0;
    const v = new THREE.Vector3(k('KeyD') - k('KeyA'), k('KeyE') - k('KeyQ'), k('KeyS') - k('KeyW'))
      .applyQuaternion(camara.quaternion).multiplyScalar(dt * (vuelo.has('ShiftLeft') ? 30 : 10));
    camara.position.add(v); orbita.target.add(v);
  }

  // ----- Selección con clic y arrastre de recursos -----
  const rayo = new THREE.Raycaster();
  rayo.layers.enable(1);
  function rayoDesde(e) {
    const r = lienzo.getBoundingClientRect();
    rayo.setFromCamera(new THREE.Vector2((e.clientX - r.left) / r.width * 2 - 1, 1 - (e.clientY - r.top) / r.height * 2), camara);
    return rayo;
  }
  function bajoElCursor(e) {
    const candidatos = motor.objetos.filter(o => o.activo && !o.oculto && !o.bloqueado && !ed.capasOcultas.has(o.capa));
    const golpe = rayoDesde(e).intersectObjects(candidatos.map(o => o.malla))[0];
    if (!golpe) return null;
    let m = golpe.object;
    while (m && !m.userData.objeto) m = m.parent;
    return m?.userData.objeto ?? null;
  }
  let pulsado = null;
  lienzo.addEventListener('pointerdown', e => pulsado = e.button === 0 && !gizmo.axis ? [e.clientX, e.clientY] : null);
  lienzo.addEventListener('pointerup', e => {
    if (!pulsado || motor.jugando || ed.herramienta === 'mano' || Math.hypot(e.clientX - pulsado[0], e.clientY - pulsado[1]) > 4) return;
    ed.seleccionar(bajoElCursor(e), e.ctrlKey || e.metaKey || e.shiftKey);
  });
  caja.ondragover = e => { if (e.dataTransfer.types.includes('glados/archivo')) { e.preventDefault(); caja.classList.add('arrastrando'); } };
  caja.ondragleave = () => caja.classList.remove('arrastrando');
  caja.ondrop = e => {
    caja.classList.remove('arrastrando');
    const ruta = e.dataTransfer.getData('glados/archivo');
    if (!ruta) return;
    e.preventDefault(); e.stopPropagation();
    const objetivo = bajoElCursor(e);
    const punto = rayoDesde(e).ray.intersectPlane(new THREE.Plane(new THREE.Vector3(0, 1, 0), 0), new THREE.Vector3()) ?? orbita.target.clone();
    ed.proyecto.soltarEnEscena(ruta, objetivo, false, punto);
  };

  // ----- Barra de la vista -----
  function pintarBarra() {
    const alternador = (texto, clave, titulo) => {
      const b = boton(texto, () => { op[clave] = !op[clave]; pintarBarra(); }, { titulo });
      b.classList.toggle('activo', op[clave]);
      return b;
    };
    const dosD = boton('2D', alternar2D, { titulo: 'Vista cenital ortográfica' });
    dosD.classList.toggle('activo', op.dosD);
    const sonido = boton('', () => { motor.silencio = !motor.silencio; pintarBarra(); }, { ico: 'audio', titulo: 'Sonido' });
    sonido.classList.toggle('activo', !motor.silencio);
    const modo = el('select', { onchange: e => { op.modo = e.target.value; e.target.blur(); } }, ...modos.map(m => el('option', {}, m)));
    modo.value = op.modo;
    $('b-escena').replaceChildren(modo, dosD, alternador('Luces', 'luces', 'Iluminación de la escena'), sonido, alternador('Efectos', 'efectos', 'Postprocesado'),
      el('span', { class: 'hueco' }), boton('Vista', e => menuBajo(e.target.closest('button'), [['Frontal', () => mirar(0, 0, 1)], ['Trasera', () => mirar(0, 0, -1)],
        ['Derecha', () => mirar(1, 0, 0)], ['Izquierda', () => mirar(-1, 0, 0)], ['Superior', () => mirar(0, 1, 0.0001)], ['Libre', () => mirar(1, 0.7, 1.4)], '-',
        ['Perspectiva o isométrica', alternarProyeccion], ['Alinear cámara de juego con la vista', () => {
          Object.assign(motor.ajustes.jugador, { distancia: Math.min(40, +camara.position.distanceTo(motor.personaje.position).toFixed(1)) });
          ed.anotar('Distancia de cámara');
        }]])),
      alternador('Rejilla', 'rejilla', 'Rejilla del suelo'), alternador('Gizmos', 'gizmos', 'Ayudas visuales'), alternador('Colisiones', 'colisiones', 'Ver las colisiones en verde'), alternador('Estadísticas', 'stats', 'Rendimiento'),
      boton('Captura', ed.captura));
  }

  // ----- Cubo de orientación -----
  const ejes = $('ejes'), g = ejes.getContext('2d');
  let puntos = [];
  function pintarEjes() {
    g.clearRect(0, 0, 96, 96);
    const q = camara.quaternion.clone().invert();
    puntos = [['X', 1, 0, 0, '#d9534f'], ['Y', 0, 1, 0, '#8ab833'], ['Z', 0, 0, 1, '#3f7fd9'], ['', -1, 0, 0, '#aaa'], ['', 0, -1, 0, '#aaa'], ['', 0, 0, -1, '#aaa']]
      .map(([n, x, y, z, color]) => { const v = new THREE.Vector3(x, y, z).applyQuaternion(q); return { n, x, y, z, color, px: 48 + v.x * 34, py: 48 - v.y * 34, d: v.z }; })
      .sort((a, b) => a.d - b.d);
    for (const p of puntos) {
      g.strokeStyle = g.fillStyle = p.color;
      g.lineWidth = 3;
      g.beginPath(); g.moveTo(48, 48); g.lineTo(p.px, p.py); g.stroke();
      g.beginPath(); g.arc(p.px, p.py, p.n ? 9 : 6, 0, 7); g.fill();
      if (p.n) { g.fillStyle = '#fff'; g.font = 'bold 11px sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(p.n, p.px, p.py); }
    }
    g.fillStyle = '#ddd'; g.fillRect(42, 42, 12, 12);
  }
  ejes.onclick = e => {
    const r = ejes.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
    const p = [...puntos].reverse().find(p => Math.hypot(p.px - x, p.py - y) < 11);
    p ? mirar(p.x, p.y || 0, p.z || (p.y ? 0.0001 : 0)) : alternarProyeccion();
  };
  $('proyeccion').textContent = 'Perspectiva';
  $('proyeccion').onclick = alternarProyeccion;

  function redimensionar() {
    const w = caja.clientWidth, h = caja.clientHeight;
    if (!w || !h) return;
    motor.redimensionar(w, h);
    renderer.shadowMap.needsUpdate = true;
    ultimoDibujo = 0;   // al cambiar el tamaño el lienzo queda en blanco
    persp.aspect = w / h; persp.updateProjectionMatrix();
    Object.assign(orto, { left: -10 * w / h, right: 10 * w / h, top: 10, bottom: -10 });
    orto.updateProjectionMatrix();
  }
  new ResizeObserver(redimensionar).observe(caja);

  // ----- Modos de dibujo -----
  const sustitutos = { Alambre: new THREE.MeshBasicMaterial({ color: 0x222222, wireframe: true }), Normales: new THREE.MeshNormalMaterial() };
  const alambreEncima = new THREE.MeshBasicMaterial({ color: 0x000000, wireframe: true, transparent: true, opacity: 0.25, depthWrite: false });
  const luzPlana = new THREE.AmbientLight(0xffffff, 2.5);
  function dibujarEscena(reloj) {
    const ui = motor.ajustes?.interfaz;
    if (ui) {
      const escala = (+(ui.escalaUi ?? 100) / 100);
      document.documentElement.style.fontSize = (13 * escala) + 'px';
      document.body.classList.toggle('sin-anim-ui', !ui.animacionesUi);
    }
    const ocultos = [];
    for (const o of motor.objetos) if (ed.capasOcultas.has(o.capa) && o.malla.visible) {
      o.malla.visible = false; ocultos.push(o);
    }
    const verRejilla = rejilla.visible;
    rejilla.visible = verRejilla && op.rejilla && (motor.ajustes.graficos?.rejilla ?? true);
    const apagadas = [];
    if (!op.luces || op.modo === 'Sin luz') {
      escena.traverse(x => { if (x.isLight && x.visible) { x.visible = false; apagadas.push(x); } });
      escena.add(luzPlana);
    }
    escena.overrideMaterial = sustitutos[op.modo] ?? null;
    motor.dibujar(camara, reloj, op.efectos && op.modo === 'Sombreado');
    renderer.autoClear = false;
    if (op.modo === 'Sombreado y alambre') {
      const fondo = escena.background;
      escena.background = null;
      escena.overrideMaterial = alambreEncima;
      renderer.render(escena, camara);
      escena.background = fondo;
    }
    escena.overrideMaterial = null;
    for (const c of contornos.children) {
      const m = c.userData.objeto.malla;
      m.updateWorldMatrix(true, false);
      c.matrix.copy(m.matrixWorld);
      c.matrixWorldNeedsUpdate = true;
    }
    renderer.clearDepth();
    renderer.render(extra, camara);
    renderer.autoClear = true;
    apagadas.forEach(x => x.visible = true);
    luzPlana.removeFromParent();
    rejilla.visible = verRejilla;
    ocultos.forEach(o => o.malla.visible = true);
  }

  // ----- Dibujo bajo demanda -----
  // Solo se redibuja cuando algo cambia; las sombras, solo cuando cambia la escena
  let pendientes = 0, ultimoDibujo = 0, acumFps = 0;
  function redibujar(sombras = false) {
    pendientes = 2;
    ayudaClave = '';
    if (sombras) renderer.shadowMap.needsUpdate = true;
  }
  for (const t of ['pointerdown', 'pointerup', 'click', 'keydown', 'keyup', 'input', 'change', 'drop'])
    addEventListener(t, () => redibujar(true), true);
  for (const t of ['pointermove', 'wheel', 'resize']) addEventListener(t, () => redibujar(), true);
  orbita.addEventListener('change', () => redibujar());
  function tocaDibujar(ahora) {
    const continuo = motor.jugando || ed.animador?.reproduciendo || (volando && vuelo.size);
    renderer.shadowMap.autoUpdate = !!(motor.jugando || ed.animador?.reproduciendo);
    // Mientras se importa o se cargan modelos, un dibujo por segundo para no frenar la carga
    if (!motor.jugando && (motor.cargando || ed.importando)) {
      if (ahora - ultimoDibujo < 1000) return false;
      renderer.shadowMap.needsUpdate = true;
    } else if (!continuo) {
      if (pendientes > 0) pendientes--;
      else if (ahora - ultimoDibujo < (motor.objetos.some(o => o.particulas) ? 33 : 1000)) return false;
    }
    ultimoDibujo = ahora;
    return true;
  }

  // ----- Bucle principal -----
  const tiempos = [];
  let antes = performance.now(), ultimoPanel = 0, ultimoAdaptativo = 0;
  function cuadro(ahora) {
    let dt = Math.min(0.1, (ahora - antes) / 1000);
    antes = ahora;
    const cfg = motor.ajustes?.rendimiento || {};
    if (motor.jugando && cfg.limitarFps) {
      const paso = 1 / Math.max(10, Math.min(240, +cfg.fpsObjetivo || 60));
      acumFps += dt;
      if (acumFps < paso) return;
      // Un único paso fijo por ciclo evita que un pico de carga ejecute
      // docenas de simulaciones y mantiene estable el coste en mapas grandes.
      acumFps = Math.min(acumFps - paso, paso * 2);
      dt = paso;
    } else {
      acumFps = 0;
    }
    tiempos.push(dt * 1000);
    if (tiempos.length > 200) tiempos.shift();
    if (motor.jugando && !motor.pausado) motor.simular(dt);
    const juego = ed.vistaCentro === 'juego';
    $('hud').hidden = !motor.jugando || !juego;
    $('ejes').style.display = juego ? 'none' : '';
    $('proyeccion').hidden = juego;
    if (ed.vistaCentro !== 'codigo' && tocaDibujar(ahora)) {
      const reloj = motor.jugando ? motor.tiempo : ahora / 1000;
      if (juego) {
        const verRejilla = motor.rejilla.visible;
        motor.rejilla.visible = false;
        motor.camaraDeJuego();
        motor.dibujar(motor.camara, reloj);
        motor.rejilla.visible = verRejilla;
      } else {
        volar(dt);
        actualizarAyudas();
        dibujarEscena(reloj);
        pintarEjes();
      }
    }
    if (ahora - ultimoPanel > 250) { ultimoPanel = ahora; rendimiento(ahora); }
  }
  function rendimiento(ahora = performance.now()) {
    const media = tiempos.slice(-30).reduce((a, b) => a + b, 0) / Math.min(30, tiempos.length);
    const i = renderer.info;
    const cfg = motor.ajustes?.rendimiento || {};
    if (cfg.calidadAdaptativa && tiempos.length >= 10 && ahora - ultimoAdaptativo > 500) {
      ultimoAdaptativo = ahora;
      const fps = 1000 / Math.max(1, media), minimo = +(cfg.fpsMinimo ?? 30);
      const actual = +(motor.ajustes.vista.resolucion ?? 1);
      const siguiente = fps < minimo ? Math.max(+(cfg.resolucionMinima ?? 0.6), actual - 0.05)
        : fps > minimo + 10 ? Math.min(1, actual + 0.05) : actual;
      if (Math.abs(siguiente - actual) >= 0.049) {
        motor.ajustes.vista.resolucion = +siguiente.toFixed(2);
        motor.aplicarAjustes();
      }
    }
    const mostrar = op.stats || !!motor.ajustes.depuracion?.mostrarFps;
    const escala = Number(motor.ajustes?.mundo?.escalaTiempo ?? 1);
    const texto = `FPS          ${Math.round(1000 / media)}\nFotograma    ${media.toFixed(1)} ms\nTiempo juego ${escala.toFixed(2)}x\nObjetos      ${motor.objetos.length}\nTriángulos   ${i.render.triangles}\nLlamadas     ${i.render.calls}\nGeometrías   ${i.memory.geometries}\nTexturas     ${i.memory.textures}`;
    $('estadisticas').hidden = !mostrar;
    if (mostrar) $('estadisticas').textContent = texto;
    if ($('rendimiento').hidden) return;
    $('datos-rendimiento').textContent = texto;
    const c = $('grafica'), x = c.getContext('2d');
    c.width = c.clientWidth; c.height = c.clientHeight;
    x.strokeStyle = '#555';
    x.fillStyle = '#999';
    for (const ms of [16.7, 33.3]) {
      const y = c.height - ms / 50 * c.height;
      x.beginPath(); x.moveTo(0, y); x.lineTo(c.width, y); x.stroke();
      x.fillText(ms + ' ms', 4, y - 3);
    }
    x.strokeStyle = '#6fd36f';
    x.beginPath();
    tiempos.forEach((t, n) => x[n ? 'lineTo' : 'moveTo'](n / 200 * c.width, c.height - Math.min(50, t) / 50 * c.height));
    x.stroke();
  }

  pintarBarra();
  return {
    marcar, encuadrar, redibujar,
    centro: () => orbita.target.clone(),
    get volando() { return !!volando; },
    alCambiarVista() { orbita.enabled = ed.vistaCentro === 'escena'; redimensionar(); colocarPivote(); },
    iniciar() { redimensionar(); renderer.setAnimationLoop(cuadro); }
  };
}
