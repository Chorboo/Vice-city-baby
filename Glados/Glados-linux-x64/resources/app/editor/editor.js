// Editor: estado, selección, historial, menús, barra de herramientas y disco.
import { crearMotor, textoHud, porDefecto, esImagen, esModelo, esAudio, interfazJuego } from '../runtime.js';
import { $, el, boton, icono, menu, menuBajo, cerrarMenu, dialogo, pedir, confirmar, paleta } from './ui.js';
import { plantillas, categorias } from './plantillas.js';
import { montarJerarquia } from './jerarquia.js';
import { montarInspector } from './inspector.js';
import { montarProyecto } from './proyecto.js';
import { montarEscena } from './escena.js';
import { progreso, finProgreso, conProgreso, leerArchivo, pintado } from './progreso.js';
import { montarIA } from './ia.js';
import { montarAnimator } from './animator.js';
import { elegirProyecto } from './inicio.js';

const prefs = { tema: 'claro', paso: 0.5, angulo: 15, escala: 0.25, iman: false, maximizar: false };
try { Object.assign(prefs, JSON.parse(localStorage.getItem('glados') ?? '{}')); } catch {}
const guardarPrefs = () => { try { localStorage.setItem('glados', JSON.stringify(prefs)); } catch {} };

const motor = await crearMotor($('vista'));
const ed = {
  progreso, finProgreso, motor, prefs, guardarPrefs,
  sel: [], herramienta: 'mover', pivote: 'centro', espacio: 'world', vistaCentro: 'escena', capasOcultas: new Set(),
  get activo() { return this.sel.at(-1) ?? null; }
};

// ---------- Mensajes ----------
ed.avisar = texto => { $('p-mensaje').textContent = texto; };
motor.registrar = (tipo, texto) => ed.proyecto?.registrar(tipo, texto);
addEventListener('error', e => motor.registrar('error', e.message));
addEventListener('unhandledrejection', e => motor.registrar('error', String(e.reason?.message ?? e.reason)));

// ---------- Selección ----------
ed.seleccionar = (lista, sumar = false) => {
  lista = [lista].flat().filter(Boolean);
  if (sumar) {
    const actual = new Set(ed.sel);
    for (const o of lista) actual.has(o) ? actual.delete(o) : actual.add(o);
    lista = [...actual];
  }
  ed.sel = lista;
  // Despliega los padres para que lo seleccionado se vea en la jerarquía
  const padres = lista.some(o=>o.padre) ? new Map(motor.objetos.map(o=>[o.uid,o])) : null;
  for (let o of lista) for (let i = 0; o?.padre && i < 50; i++) { ed.plegados?.delete(o.padre); o = padres.get(o.padre); }
  if (lista.length) ed.ajuste = null, ed.archivo = null;
  ed.refrescar();
};
ed.verAjuste = nombre => {
  ed.sel = []; ed.archivo = null; ed.ajuste = nombre;
  document.querySelector('[data-tab="inspector"]')?.click?.();
  ed.refrescar();
};
ed.verArchivo = ruta => { ed.sel = []; ed.ajuste = null; ed.archivo = ruta; ed.refrescar(); };
ed.refrescar = () => {
  ed.sel = ed.sel.filter(motor.contiene);
  ed.jerarquia.pintar();
  ed.inspector.pintar();
  ed.escena3d.marcar();
  ed.animador?.pintar();
  ed.escena3d.redibujar(true);
};

// ---------- Historial ----------
const historial = [];
let posicion = -1;
ed.anotar = (nombre = 'Cambio') => {
  if (motor.jugando) return;
  const foto = motor.serializar(false);
  if (historial[posicion]?.foto === foto) return;
  historial.splice(posicion + 1, Infinity, { foto, nombre });
  // Como mucho 100 pasos y unos 100 millones de caracteres en memoria
  let total = historial.reduce((s, h) => s + h.foto.length, 0);
  while (historial.length > 2 && (historial.length > 100 || total > 1e8)) total -= historial.shift().foto.length;
  posicion = historial.length - 1;
};
ed.reiniciarHistorial = () => { historial.length = 0; posicion = -1; ed.anotar('Abrir'); };
const restaurar = foto => {
  const uids = ed.sel.map(o => o.uid);
  motor.cargar(foto);
  ed.sel = uids.map(u => motor.objetos.find(o => o.uid === u)).filter(Boolean);
  ed.refrescar();
};
ed.deshacer = (n = -1) => {
  if (motor.jugando || !historial[posicion + n]) return;
  const nombre = n < 0 ? historial[posicion].nombre : historial[posicion + n].nombre;
  posicion += n;
  restaurar(historial[posicion].foto);
  ed.avisar((n < 0 ? 'Deshecho: ' : 'Rehecho: ') + nombre);
};
ed.verHistorial = () => {
  const lista = el('div', {}, ...historial.map((h, i) => el('div', { class: 'fila' + (i === posicion ? ' sel' : ''),
    onclick: () => { d.close(); ed.deshacer(i - posicion); } }, `${i + 1}. ${h.nombre}`)));
  const d = dialogo('Historial de cambios', lista);
};

// ---------- Operaciones sobre objetos ----------
ed.nombreLibre = base => {
  const nombres = new Set(motor.objetos.map(o => o.nombre));
  if (!nombres.has(base)) return base;
  let i = 1;
  while (nombres.has(`${base} (${i})`)) i++;
  return `${base} (${i})`;
};
ed.crearPlantilla = (nombre, padre) => {
  const centro = ed.escena3d.centro();
  const piezas = plantillas[nombre].map(p => motor.crear({ ...p, nombre: ed.nombreLibre(p.nombre ?? nombre),
    x: +(centro.x + (p.x ?? 0)).toFixed(2), z: +(centro.z + (p.z ?? 0)).toFixed(2), padre: padre?.uid ?? '' })).filter(Boolean);
  ed.seleccionar(piezas);
  ed.anotar('Crear ' + nombre);
};
const datosDe = o => {
  const { id, malla, huella, origen, base, imagen, rotVista, ...d } = o;
  return JSON.parse(JSON.stringify(d));
};
ed.datosDe = datosDe;
ed.descendientes = lista => {
  const hijos = new Map();
  for (const o of motor.objetos) if (o.padre) (hijos.get(o.padre) ?? hijos.set(o.padre, []).get(o.padre)).push(o);
  const todos = new Set(lista), cola = [...todos];
  for (const p of cola) for (const h of hijos.get(p.uid) ?? []) if (!todos.has(h)) { todos.add(h); cola.push(h); }
  return cola;
};
// Copia conservando la jerarquía interna
ed.pegarDatos = (datos, desplazar = 1) => {
  const uids = new Map(datos.map(d => [d.uid, Math.random().toString(36).slice(2, 10)]));
  const nuevos = datos.map(d => motor.crear({ ...d, uid: uids.get(d.uid), padre: uids.get(d.padre) ?? d.padre,
    x: d.x + desplazar, nombre: ed.nombreLibre(d.nombre) })).filter(Boolean);
  ed.seleccionar(nuevos);
  return nuevos;
};
let portapapeles = [];
ed.copiar = () => { portapapeles = ed.descendientes(ed.sel).map(datosDe); ed.avisar(`${portapapeles.length} objeto(s) copiado(s)`); };
ed.pegar = () => { if (portapapeles.length) { ed.pegarDatos(portapapeles); ed.anotar('Pegar'); } };
ed.duplicar = () => { if (ed.sel.length) { ed.pegarDatos(ed.descendientes(ed.sel).map(datosDe)); ed.anotar('Duplicar'); } };
ed.borrar = () => {
  const lista = ed.descendientes(ed.sel.filter(o => !o.bloqueado && !motor.esFijo(o))).filter(o => !motor.esFijo(o));
  if (!lista.length) return;
  lista.forEach(o => motor.quitar(o));
  ed.sel = [];
  ed.refrescar();
  ed.anotar('Borrar');
};
ed.cortar = () => { ed.copiar(); ed.borrar(); };
ed.renombrar = async (o = ed.activo) => {
  if (!o) return;
  const n = await pedir('Renombrar objeto', o.nombre);
  if (n) { o.nombre = n; ed.refrescar(); ed.anotar('Renombrar'); }
};
ed.agrupar = () => {
  if (!ed.sel.length) return;
  const media = k => ed.sel.reduce((s, o) => s + o[k], 0) / ed.sel.length;
  const g = motor.crear({ nombre: ed.nombreLibre('Grupo'), forma: 'vacio', solido: false, x: media('x'), y: media('y'), z: media('z') });
  if (!g) return;
  ed.sel.forEach(o => o.padre = g.uid);
  ed.seleccionar(g);
  ed.anotar('Agrupar');
};
const cambiarVarios = (nombre, cambio) => {
  if (!ed.sel.length) return;
  ed.sel.filter(o => !o.bloqueado).forEach((o, i) => { cambio(o, i); motor.aplicarFisica(o); motor.aplicarAspecto(o); });
  ed.refrescar();
  ed.anotar(nombre);
};
ed.alSuelo = () => cambiarVarios('Apoyar en el suelo', o => o.y = o.alto / 2);
ed.alinear = k => { const v = ed.activo?.[k]; cambiarVarios('Alinear ' + k, o => o[k] = v); };
ed.distribuir = k => {
  const orden = [...ed.sel].sort((a, b) => a[k] - b[k]);
  if (orden.length < 3) return ed.avisar('Selecciona al menos tres objetos para distribuir');
  const a = orden[0][k], paso = (orden.at(-1)[k] - a) / (orden.length - 1);
  cambiarVarios('Distribuir ' + k, o => o[k] = a + paso * orden.indexOf(o));
};
ed.ajustarRejilla = () => cambiarVarios('Ajustar a la rejilla', o => ['x', 'y', 'z'].forEach(k => o[k] = Math.round(o[k] / prefs.paso) * prefs.paso));
ed.colorAleatorio = () => cambiarVarios('Color aleatorio', o => o.color = '#' + new motor.THREE.Color().setHSL(Math.random(), 0.65, 0.55).getHexString());
const repetir = (nombre, posiciones) => {
  const base = ed.activo;
  if (!base) return ed.avisar('Selecciona primero un objeto');
  const d = datosDe(base);
  const nuevos = posiciones(base).map(p => motor.crear({ ...d, ...p, uid: '', nombre: ed.nombreLibre(base.nombre) })).filter(Boolean);
  ed.seleccionar([base, ...nuevos]);
  ed.anotar(nombre);
};
ed.matriz = async () => {
  const t = await pedir('Matriz: columnas, filas, separación', '3, 3, 2');
  if (!t) return;
  const [c, f, s] = t.split(',').map(Number);
  if (!(c > 0 && f > 0 && c * f <= 400 && Number.isFinite(s))) return ed.avisar('Valores no válidos (máximo 400 copias)');
  repetir('Matriz', o => Array.from({ length: c * f - 1 }, (_, i) => ({ x: o.x + ((i + 1) % c) * s, z: o.z + Math.floor((i + 1) / c) * s })));
};
ed.circulo = () => repetir('Repetir en círculo', o => Array.from({ length: 11 }, (_, i) => {
  const a = (i + 1) / 12 * Math.PI * 2;
  return { x: o.x - 5 + Math.cos(a) * 5, z: o.z + Math.sin(a) * 5 };
}));
ed.esparcir = () => repetir('Esparcir', () => Array.from({ length: 10 }, () => ({ x: Math.random() * 30 - 15, z: Math.random() * 30 - 15 })));

// ---------- Modo de juego ----------
let vistaAntes = 'escena';
ed.jugar = () => {
  if (motor.jugando) return ed.parar();
  cerrarMenu();
  ed.animador.parar();
  document.activeElement?.blur();
  ed.anotar('Antes de jugar');
  if (ed.proyecto.limpiarAlJugar) ed.proyecto.limpiar();
  const uids = ed.sel.map(o => o.uid);
  vistaAntes = ed.vistaCentro;
  if (!motor.jugar()) return ed.proyecto.pestana('consola');
  ed.uidsAntes = uids;
  document.body.classList.add('jugando');
  $('principal').classList.toggle('maximizado', prefs.maximizar);
  ed.verCentro('juego');
  ed.refrescar();
  pintarHerramientas();
  ed.avisar('Jugando · Esc: ajustes · Ctrl+P: volver al editor');
};
ed.parar = () => {
  if (!motor.jugando) return;
  motor.parar();
  document.body.classList.remove('jugando');
  ed.sel = (ed.uidsAntes ?? []).map(u => motor.objetos.find(o => o.uid === u)).filter(Boolean);
  ed.verCentro(vistaAntes === 'juego' ? 'escena' : vistaAntes);
  ed.refrescar();
  pintarHerramientas();
  ed.avisar('Editando');
};
ed.pausar = () => { if (motor.jugando) { motor.pausado = !motor.pausado; pintarHerramientas(); } };
ed.avanzar = () => { if (motor.jugando) { motor.pausado = true; motor.simular(1 / 60); pintarHerramientas(); } };

// ---------- Vista central ----------
ed.verCentro = v => {
  ed.vistaCentro = v;
  $('vista').hidden = v === 'codigo';
  $('codigo').hidden = v !== 'codigo';
  $('b-escena').hidden = v !== 'escena';
  $('t-centro').replaceChildren(...[['escena', 'Escena', 'rejilla'], ['juego', 'Juego', 'jugar'], ['codigo', 'Código', 'script']]
    .map(([id, t, i]) => el('span', { class: 'pestana' + (id === v ? ' activa' : ''), onclick: () => ed.verCentro(id) }, icono(i), t)));
  ed.escena3d?.alCambiarVista();
};

// ---------- Herramientas ----------
ed.usar = h => { ed.herramienta = h; ed.escena3d.marcar(); pintarHerramientas(); };
function pintarHerramientas() {
  const marcado = (b, si) => { b.classList.toggle('activo', !!si); return b; };
  $('g-herramientas').replaceChildren(...[['mano', 'Mano (Q)'], ['mover', 'Mover (W)'], ['rotar', 'Rotar (E)'], ['escalar', 'Escalar (R)']]
    .map(([h, t]) => marcado(boton('', () => ed.usar(h), { ico: h, titulo: t }), ed.herramienta === h)));
  $('g-pivote').replaceChildren(
    boton(ed.pivote === 'centro' ? 'Centro' : 'Pivote', () => { ed.pivote = ed.pivote === 'centro' ? 'pivote' : 'centro'; ed.escena3d.marcar(); pintarHerramientas(); }, { titulo: 'Punto de giro (Z)' }),
    boton(ed.espacio === 'world' ? 'Global' : 'Local', () => { ed.espacio = ed.espacio === 'world' ? 'local' : 'world'; ed.escena3d.marcar(); pintarHerramientas(); }, { titulo: 'Ejes (X)' }),
    marcado(boton('Imán', () => { prefs.iman = !prefs.iman; guardarPrefs(); ed.escena3d.marcar(); pintarHerramientas(); }, { titulo: 'Ajuste a incrementos' }), prefs.iman));
  $('g-juego').replaceChildren(
    marcado(boton('', ed.jugar, { ico: motor.jugando ? 'parar' : 'jugar', titulo: 'Jugar o parar (Ctrl+P)' }), motor.jugando),
    marcado(boton('', ed.pausar, { ico: 'pausa', titulo: 'Pausa (Ctrl+Mayús+P)' }), motor.pausado),
    boton('', ed.avanzar, { ico: 'paso', titulo: 'Avanzar un fotograma' }));
  $('g-derecha').replaceChildren(
    boton('Importar Blender', ed.importarBlender),
    boton('Proyectos', ed.pantallaProyectos),
    boton('Guardar', ed.guardarAhora, { titulo: 'Ctrl+S' }),
    boton('Rendimiento', () => ed.inspector.abrir('Rendimiento'), { titulo: 'FPS, memoria y mapas grandes' }),
    boton('Gráficos', () => ed.inspector.abrir('Gráficos'), { titulo: 'Calidad de imagen y resolución' }),
    boton('Buscar (Ctrl+K)', abrirPaleta),
    boton('Capas', e => menuBajo(e.target.closest('button'), ['Default', 'Entorno', 'Jugabilidad', 'Luces', 'Efectos'].map(c =>
      [(ed.capasOcultas.has(c) ? '[  ] ' : '[x] ') + c, () => { ed.capasOcultas.has(c) ? ed.capasOcultas.delete(c) : ed.capasOcultas.add(c); }]))),
    boton('Disposición', e => menuBajo(e.target.closest('button'), Object.keys(disposiciones).map(n => [n, () => disponer(n)]))));
}

const disposiciones = { 'Predeterminada': ['230px', '330px', '240px'], 'Escena amplia': ['180px', '270px', '150px'],
  'Inspector ancho': ['220px', '460px', '240px'], 'Proyecto grande': ['230px', '330px', '420px'], 'Solo escena': ['0px', '0px', '0px'] };
function disponer(n) {
  disposiciones[n].forEach((v, i) => document.documentElement.style.setProperty(['--izq', '--der', '--abajo'][i], v));
}
for (const d of document.querySelectorAll('.divisor')) d.onpointerdown = e => {
  const v = d.dataset.var, horizontal = d.classList.contains('h');
  const inicio = horizontal ? e.clientY : e.clientX, antes = parseInt(getComputedStyle(document.documentElement).getPropertyValue(v));
  d.setPointerCapture(e.pointerId);
  d.onpointermove = m => document.documentElement.style.setProperty(v,
    Math.max(0, antes + ((horizontal ? m.clientY : m.clientX) - inicio) * d.dataset.signo) + 'px');
  d.onpointerup = () => d.onpointermove = null;
};

ed.tema = t => { prefs.tema = t; document.documentElement.classList.toggle('oscuro', t === 'oscuro'); guardarPrefs(); };

// ---------- Disco, importación y exportación ----------
let abierto = false, guardado = '', ocupado = false, enviados = new Map(), coste = 0;
ed.guardar = async (manual) => {
  if (!abierto || ocupado || !window.disco || motor.jugando) return;
  const antes = performance.now();
  const escena = motor.serializar(false), archivos = motor.archivos;
  coste = performance.now() - antes;
  const cambios = Object.fromEntries(Object.entries(archivos).filter(([n, t]) => enviados.get(n) !== t));
  const borrados = [...enviados.keys()].some(n => !(n in archivos));
  if (manual !== true && escena === guardado && !borrados && !Object.keys(cambios).length) return;
  ocupado = true;
  const grande = manual === true || Object.values(cambios).reduce((s, t) => s + t.length, 0) > 2e6;
  try {
    if (grande) { progreso('Guardando'); await pintado(); }
    await window.disco.guardar(escena, cambios, Object.keys(archivos));
    guardado = escena; enviados = new Map(Object.entries(archivos));
    ed.avisar('Guardado ' + new Date().toLocaleTimeString());
  } catch (e) { motor.registrar('error', 'No se pudo guardar: ' + e.message); }
  ocupado = false;
  if (grande) finProgreso();
};
const cambiarProyecto = async accion => {
  if (!window.disco) return ed.avisar('Disponible solo en la aplicación de escritorio');
  ed.parar();
  await ed.guardar();
  if (await accion() !== false) { sessionStorage.setItem('directo', '1'); location.reload(); }
};
ed.nuevoProyecto = async () => { const n = await pedir('Nombre del nuevo proyecto'); if (n) cambiarProyecto(() => window.disco.nuevo(n)); };
ed.abrirProyecto = () => cambiarProyecto(() => window.disco.elegir());
ed.pantallaProyectos = async () => { ed.parar(); await ed.guardar(); location.reload(); };
ed.guardarAhora = () => ed.guardar(true);
ed.guardarComo = async () => {
  if (!window.disco) return ed.avisar('Disponible solo en la aplicación de escritorio');
  const n = await pedir('Guardar una copia del proyecto como');
  if (!n) return;
  ed.parar(); await ed.guardar();
  try { await window.disco.nuevo(n); enviados = new Map(); await ed.guardarAhora(); $('p-ruta').textContent = (await window.disco.abrir()).carpeta; }
  catch (e) { motor.registrar('error', e.message); ed.avisar('No se pudo guardar la copia: mira la consola'); }
};

ed.descargar = (nombre, contenido, tipo) => {
  const a = el('a', { href: contenido.startsWith?.('data:') ? contenido : URL.createObjectURL(new Blob([contenido], { type: tipo })), download: nombre });
  a.click();
};
ed.exportar = async () => {
  if (!window.disco?.motor) return ed.avisar('Exportar solo está disponible en la aplicación de escritorio');
  ed.parar();
  progreso('Preparando la exportación', 0.1); await pintado();
  const { runtime, wasm } = await window.disco.motor();
  progreso('Empaquetando escena y modelos', 0.4); await pintado();
  const json = motor.serializar(true).replace(/</g, '\\u003c');
  const mapa = { imports: { three: 'https://cdn.jsdelivr.net/npm/three@0.170.0/build/three.module.js',
    'three/addons/': 'https://cdn.jsdelivr.net/npm/three@0.170.0/examples/jsm/' } };
  const fin = '</scr' + 'ipt>';
  const html = `<!DOCTYPE html><html lang="es"><head><meta charset="UTF-8"><title>Juego</title>
<style>body{margin:0;overflow:hidden}canvas{display:block}</style>
<script type="importmap">${JSON.stringify(mapa)}${fin}
<script type="application/json" id="datos">${json}${fin}</head><body>
<script>${wasm}${fin}
<script type="module">${runtime}\narrancarJugador();${fin}</body></html>`;
  progreso('Escribiendo el archivo', 0.9); await pintado();
  ed.descargar('mi-juego.html', html, 'text/html');
  finProgreso();
  motor.registrar('info', 'Juego exportado como mi-juego.html');
};
ed.exportarSteam = async () => {
  if (!window.disco?.exportarSteam) return ed.avisar('La exportación Steam requiere la aplicación de escritorio Linux');
  try {
    ed.parar();
    progreso('Preparando build de Steam', 0.1); await pintado();
    const { runtime, wasm } = await window.disco.motor();
    const json = motor.serializar(true).replace(/</g, '\\u003c');
    const mapa = { imports: {
      three: './node_modules/three/build/three.module.js',
      'three/addons/': './node_modules/three/examples/jsm/'
    }};
    const fin = '</scr' + 'ipt>';
    const html = `<!DOCTYPE html><html lang="es"><head><meta charset="UTF-8"><title>${motor.ajustes?.titulo ?? 'Juego'}</title>
<style>html,body{margin:0;overflow:hidden;background:#000}canvas{display:block}</style>
<script type="importmap">${JSON.stringify(mapa)}${fin}
<script type="application/json" id="datos">${json}${fin}</head><body>
<script>${wasm}${fin}
<script type="module">${runtime}\narrancarJugador();${fin}</body></html>`;
    const ruta = await window.disco.exportarSteam(html, motor.ajustes?.titulo || 'MiJuego');
    finProgreso();
    if (ruta) ed.avisar(`Build Steam creado en ${ruta}`);
  } catch (e) {
    finProgreso(); motor.registrar('error', 'No se pudo exportar para Steam: ' + e.message);
    ed.avisar('Falló la exportación Steam; revisa la consola.');
  }
};
const elegirFichero = (tipos, varios, hacer) => {
  const i = el('input', { type: 'file', accept: tipos, multiple: varios });
  i.onchange = () => hacer([...i.files]);
  i.click();
};
ed.importarJuego = () => elegirFichero('.html,.json', false, async ([f]) => {
  try {
    const texto = await leerArchivo(f, true);
    progreso('Analizando el juego'); await pintado(); finProgreso();
    const d = new DOMParser().parseFromString(texto, 'text/html').getElementById('datos');
    const datos = JSON.parse(d ? d.textContent : texto);
    if (!Array.isArray(datos.objetos)) throw new Error('el archivo no contiene una escena');
    if (!await confirmar('Se sustituirá la escena actual. Los scripts del archivo importado se ejecutarán al pulsar Jugar. Impórtalo solo si confías en su origen.')) return;
    ed.parar();
    datos.archivos = { ...motor.archivos, ...datos.archivos };
    await conProgreso('Importando juego', () => motor.cargar(datos));
    ed.sel = [];
    ed.proyecto.pintar(); ed.refrescar(); ed.anotar('Importar juego');
  } catch (e) { motor.registrar('error', 'No se pudo importar: ' + e.message); }
});
ed.importarBlender = () => elegirFichero('.glb,.fbx,.obj,image/*', true, async lista => {
  const f = lista.find(x => /\.(glb|fbx|obj)$/i.test(x.name));
  if (!f) return motor.registrar('error', 'Selecciona un modelo .glb, .fbx u .obj (puedes añadir también sus imágenes de textura)');
  if (f.size > 380e6) return motor.registrar('error', `${f.name} pesa ${Math.round(f.size / 1e6)} MB y el máximo es unos 380 MB. Divídelo o reduce las texturas en Blender.`);
  ed.parar();
  const ruta = ed.proyecto.rutaLibre('modelos/' + f.name.replace(/\.\w+$/, ''), f.name.match(/\.\w+$/)[0].toLowerCase());
  try {
    motor.archivos['modelos/'] ??= '';
    motor.archivos['imagenes/'] ??= '';
    // Importa también las texturas seleccionadas para que FBX/OBJ/GLTF externas se resuelvan
    for (const img of lista) if (img !== f && esImagen(img.name)) {
      const nombre = img.name.replace(/[^\w.\-]/g, '_'), ext = (nombre.match(/\.\w+$/)?.[0] ?? '.png').toLowerCase();
      const destino = ed.proyecto.rutaLibre('imagenes/' + nombre.replace(/\.\w+$/, ''), ext);
      motor.archivos[destino] = await leerArchivo(img, false);
    }
    motor.archivos[ruta] = await leerArchivo(f, /\.obj$/i.test(ruta));
    ed.avisar('Separando el modelo en piezas…');
    await ed.separar(ruta);
    finProgreso();
  } catch (e) { finProgreso(); motor.registrar('error', 'No se pudo importar el modelo: ' + e.message); }
});
ed.separar = async (ruta, punto, viejo) => {
  try {
    ocupado = ed.importando = true;
    progreso('Analizando el modelo'); await pintado();
    const nuevos = await motor.importarPiezas(ruta, f => progreso('Creando piezas y colisiones', f)), raiz = nuevos[0];
    for (const o of nuevos.slice(1)) if (nuevos.some(h => h.padre === o.uid)) ed.plegados.add(o.uid);
    // Mueve el conjunto al punto donde se soltó o donde estaba el objeto sin separar
    const piezas = nuevos.filter(o => o.pieza >= 0), caja = new motor.THREE.Box3();
    piezas.forEach(o => caja.expandByObject(o.malla));
    const c = caja.getCenter(new motor.THREE.Vector3());
    const dx = viejo ? viejo.x - c.x : punto ? punto.x - c.x : 0, dz = viejo ? viejo.z - c.z : punto ? punto.z - c.z : 0;
    const dy = viejo ? viejo.y - viejo.alto / 2 - caja.min.y : 0;
    for (const o of nuevos) {
      o.x += dx; o.y += dy; o.z += dz;
      o.anims = o.anims.map(a => ({ ...a, claves: a.claves.map(k => ({ ...k, x: k.x + dx, y: k.y + dy, z: k.z + dz })) }));
      motor.aplicarFisica(o); motor.aplicarAspecto(o);
    }
    if (viejo) motor.quitar(viejo);
    ed.proyecto.pintar(); ed.seleccionar(raiz); ed.escena3d.encuadrar(); ed.anotar('Importar modelo');
    ed.avisar(`${piezas.length} pieza(s). Pulsa la flecha para ver el contenido`);
  } catch (e) { motor.registrar('error', 'No se pudo separar el modelo: ' + e.message); }
  ocupado = ed.importando = false; finProgreso();
  ed.escena3d.redibujar(true);
};
ed.jugadorA = p => {
  Object.assign(motor.ajustes.jugador, { inicioX: +p.x.toFixed(2), inicioY: +(p.y + 0.05).toFixed(2), inicioZ: +p.z.toFixed(2) });
  motor.aplicarAjustes(); ed.refrescar(); ed.anotar('Mover jugador');
};
ed.importarArchivos = () => elegirFichero('image/*,audio/*,.js,.txt,.json,.glb,.gltf,.obj,.fbx,.stl', true, lista => ed.proyecto.importar(lista));
ed.captura = () => ed.descargar('captura.png', motor.renderer.domElement.toDataURL('image/png'));
ed.nuevaEscena = async () => {
  if (!await confirmar('Se quitarán todos los objetos de la escena actual.')) return;
  ed.parar();
  motor.cargar({ version: 3, objetos: [] });
  ed.sel = []; ed.refrescar(); ed.anotar('Nueva escena');
};

// ---------- Menús (ventanas, no listas desplegables) ----------
function abrirVentanaMenu(titulo, grupos) {
  const q = el('input', { type:'search', class:'buscador-menu', placeholder:'Buscar opción...' });
  const cont = el('div', { class:'rejilla-menu' });
  const render = () => {
    const term = q.value.trim().toLowerCase();
    cont.replaceChildren(...grupos.map(g => {
      const items = g.items.filter(it => !term || it[0].toLowerCase().includes(term) || (it[2]||'').toLowerCase().includes(term));
      if (!items.length) return null;
      return el('div', { class:'grupo-menu' }, el('h3', {}, g.titulo),
        ...items.map(([texto, accion, atajo]) => el('div', { class:'item-menu', onclick: () => { d.close(); accion?.(); } }, el('span', {}, texto), el('small', {}, atajo || ''))));
    }).filter(Boolean));
    if (!cont.children.length) cont.append(el('div', { class:'aviso' }, 'No hay resultados.'));
  };
  q.oninput = render;
  const cuerpo = el('div', { class:'ventana-menu' }, q, cont);
  const d = dialogo(titulo, cuerpo, [['Cerrar']]);
  render();
  return d;
}

ed.exportarAnimaciones = () => {
  const lista = ed.sel.length ? ed.sel : motor.objetos;
  const datos = lista.filter(o => (o.anims?.length)).map(o => ({ nombre:o.nombre, uid:o.uid, anims:o.anims }));
  if (!datos.length) return ed.avisar('No hay animaciones para exportar (selecciona un objeto con animaciones).');
  ed.descargar('animaciones.json', JSON.stringify({ version:1, animaciones: datos }, null, 2), 'application/json');
  ed.avisar(`Animaciones exportadas (${datos.length} objeto(s)).`);
};
ed.vistaRTX = async () => {
  try {
    if (!window.disco?.vulkan?.malla) throw Error('La vista RTX requiere Glados para Linux.');
    if (motor.cargando) throw Error('Espera a que se carguen los modelos.');
    if (!motor.ajustes.raytracing.habilitado || motor.ajustes.raytracing.backend==='Raster fallback') throw Error('Activa Vulkan KHR en Iluminación → Ray tracing.');
    const datos=motor.mallaRT(ed.vistaCentro==='juego'?motor.camara:ed.escena3d.camara);
    const gpu=await window.disco.vulkan.malla(datos,motor.ajustes.raytracing.escalador);
    ed.avisar(`${gpu} · ${datos[0]} triángulos · Esc para cerrar`);
  } catch(e) { ed.avisar(e.message); motor.registrar('error',e.message); }
};
ed.importarClips = o => elegirFichero('.glb,.gltf,.fbx,.bvh', true, async archivos => {
  for (const f of archivos) {
    try {
      if (!o || motor.jugando || !motor.objetos.includes(o)) throw Error('Selecciona un modelo completo fuera de la partida.');
      const nombres = await motor.importarClips(o,f.name,await f.arrayBuffer());
      ed.anotar('Importar animaciones'); ed.refrescar();
      ed.avisar('Clips añadidos: '+nombres.join(', '));
    } catch (e) { ed.avisar(e.message); motor.registrar('error',f.name+': '+e.message); }
  }
});
ed.importarAnimaciones = () => elegirFichero('.json', false, async ([f]) => {
  try {
    const datos = JSON.parse(await leerArchivo(f, true));
    const lista = Array.isArray(datos?.animaciones) ? datos.animaciones : Array.isArray(datos) ? datos : [];
    if (!lista.length) throw new Error('formato no reconocido');
    let aplicadas = 0;
    for (const item of lista) {
      const destino = (ed.sel.length ? ed.sel : motor.objetos).find(o => o.uid === item.uid) || motor.objetos.find(o => o.nombre === item.nombre) || ed.activo;
      if (destino && Array.isArray(item.anims)) { destino.anims = item.anims; aplicadas++; }
    }
    ed.refrescar(); ed.anotar('Importar animaciones');
    ed.avisar(`Animaciones importadas en ${aplicadas} objeto(s).`);
  } catch (e) { motor.registrar('error', 'No se pudieron importar animaciones: ' + e.message); }
});

const menus = {
  Archivo: () => abrirVentanaMenu('Archivo', [
    { titulo:'Proyecto', items:[['Nuevo proyecto...', ed.nuevoProyecto], ['Abrir proyecto...', ed.abrirProyecto], ['Pantalla de proyectos', ed.pantallaProyectos], ['Abrir carpeta del proyecto', () => window.disco?.ver()]] },
    { titulo:'Guardar', items:[['Guardar', ed.guardarAhora, 'Ctrl+S'], ['Guardar como...', ed.guardarComo], ['Guardar escena como...', () => ed.proyecto.guardarEscena()]] },
    { titulo:'Importar / Exportar', items:[['Importar archivos...', ed.importarArchivos], ['Importar modelo de Blender...', ed.importarBlender], ['Importar juego...', ed.importarJuego], ['Exportar juego (HTML)', ed.exportar], ['Exportar build para Steam (Linux)', ed.exportarSteam], ['Captura de pantalla', ed.captura], ['Exportar animaciones (.json)', ed.exportarAnimaciones], ['Importar animaciones (.json)', ed.importarAnimaciones]] },
    { titulo:'Escena', items:[['Nueva escena', ed.nuevaEscena],['Importar clips al modelo seleccionado (FBX, GLB, glTF, BVH)',()=>ed.importarClips(ed.activo)]] },
  ]),
  Editar: () => abrirVentanaMenu('Editar', [
    { titulo:'Historial', items:[['Deshacer', () => ed.deshacer(-1), 'Ctrl+Z'], ['Rehacer', () => ed.deshacer(1), 'Ctrl+Y'], ['Historial...', ed.verHistorial]] },
    { titulo:'Portapapeles', items:[['Cortar', ed.cortar, 'Ctrl+X'], ['Copiar', ed.copiar, 'Ctrl+C'], ['Pegar', ed.pegar, 'Ctrl+V'], ['Duplicar', ed.duplicar, 'Ctrl+D'], ['Borrar', ed.borrar, 'Supr']] },
    { titulo:'Selección', items:[['Seleccionar todo', () => ed.seleccionar([...motor.objetos]), 'Ctrl+A'], ['Deseleccionar', () => ed.seleccionar([])]] },
    { titulo:'Preferencias', items:[['Teclado y mando',()=>ed.inspector.abrir('Entrada')],['Preferencias...', preferencias]] },
  ]),
  Objeto: () => abrirVentanaMenu('Crear objeto', categorias.map((c) => ({ titulo: c[0], items: c[1].map(n => [n, () => ed.crearPlantilla(n)]) }))),
  Componente: () => abrirVentanaMenu('Componentes', [{ titulo:'Añadir componente', items:(ed.inspector.menuComponentes?.() ?? []).filter(x=>x!=='-').map(([t,a,atajo])=>[t,a,atajo]) }]),
  Herramientas: () => abrirVentanaMenu('Herramientas', [
    { titulo:'Vulkan RTX', items:[['Vista RTX de la escena · instantánea', ed.vistaRTX]] },
    { titulo:'Organizar', items:[['Agrupar en objeto vacío', ed.agrupar, 'Ctrl+G'], ['Apoyar en el suelo', ed.alSuelo, 'Fin'], ['Ajustar a la rejilla', ed.ajustarRejilla]] },
    { titulo:'Alinear / Distribuir', items:[['Alinear en X', () => ed.alinear('x')], ['Alinear en Y', () => ed.alinear('y')], ['Alinear en Z', () => ed.alinear('z')], ['Distribuir en X', () => ed.distribuir('x')], ['Distribuir en Z', () => ed.distribuir('z')]] },
    { titulo:'Repetir', items:[['Repetir en matriz...', ed.matriz], ['Repetir en círculo', ed.circulo], ['Esparcir 10 copias', ed.esparcir], ['Color aleatorio', ed.colorAleatorio]] },
    { titulo:'Assets', items:[['Guardar como prefab', () => ed.proyecto.crearPrefab()], ['Guardar material', () => ed.proyecto.crearMaterial()]] },
  ]),
  Ventana: () => abrirVentanaMenu('Ventana y configuración', [
    { titulo:'Juego / Mundo', items:[['Jugador', () => ed.verAjuste('Jugador')], ['Cámara', () => ed.verAjuste('Cámara')], ['Entrada', () => ed.verAjuste('Entrada')], ['Mundo', () => ed.verAjuste('Mundo')], ['Físicas', () => ed.verAjuste('Físicas')], ['Jugabilidad', () => ed.verAjuste('Jugabilidad')]] },
    { titulo:'Visual', items:[['Iluminación', () => ed.verAjuste('Iluminación')], ['Cielo', () => ed.verAjuste('Cielo')], ['Niebla', () => ed.verAjuste('Niebla')], ['Gráficos', () => ed.verAjuste('Gráficos')], ['Render', () => ed.verAjuste('Render')], ['Rendimiento', () => ed.verAjuste('Rendimiento')]] },
    { titulo:'Sistema', items:[['Audio', () => ed.verAjuste('Audio')], ['Interfaz', () => ed.verAjuste('Interfaz')], ['Depuración', () => ed.verAjuste('Depuración')]] },
    { titulo:'Paneles', items:[['Proyecto', () => ed.proyecto.pestana('proyecto')], ['Consola', () => ed.proyecto.pestana('consola')], ['Rendimiento panel', () => ed.proyecto.pestana('rendimiento')], ['Inspector', () => { document.querySelector('[data-tab="inspector"]')?.click?.(); }]] },
     { titulo:'Temas', items:[['Tema Cobre (claro)', () => ed.tema('claro')], ['Tema Violeta Noir (oscuro)', () => ed.tema('oscuro')]] },
  ]),
  'Render RTX': () => abrirVentanaMenu('Render RTX y calidad', [
    { titulo:'Iluminación', items:[['Sol y sombras', () => ed.inspector.abrir('Iluminación')], ['Reflejos SSR', () => ed.inspector.abrir('Iluminación',1)], ['Vulkan RT · experimental', () => ed.inspector.abrir('Iluminación',2)]] },
    { titulo:'Calidad', items:[['Postprocesado', () => ed.inspector.abrir('Render')], ['Color y estilo', () => ed.inspector.abrir('Render',1)], ['Perfiles de calidad', () => ed.inspector.abrir('Gráficos',1)], ['FPS y rendimiento', () => ed.inspector.abrir('Rendimiento')]] },
  ]),
  Ayuda: () => abrirVentanaMenu('Ayuda', [
    { titulo:'Guías', items:[['Atajos de teclado', atajos], ['Guía de scripts', guiaScripts]] },
  ])
};
for (const [nombre, abrir] of Object.entries(menus)) {
  const nombres = { Objeto:'Crear', Componente:'Añadir', Herramientas:'Acciones', Ventana:'Configuración' };
  const b = el('button', { onclick: () => abrir(), title: nombre }, nombres[nombre] ?? nombre);
  $('menus').append(b);
}

function preferencias() {
  const num = (t, k) => el('div', { class: 'campo' }, el('label', {}, t), el('input', { type: 'number', value: prefs[k], step: 'any',
    onchange: e => { if (+e.target.value > 0) prefs[k] = +e.target.value; guardarPrefs(); ed.escena3d.marcar(); } }));
  dialogo('Preferencias', el('div', {}, num('Incremento de posición', 'paso'), num('Incremento de giro (grados)', 'angulo'), num('Incremento de escala', 'escala'),
    el('div', { class: 'campo' }, el('label', {}, 'Maximizar al jugar'), el('input', { type: 'checkbox', checked: prefs.maximizar,
      onchange: e => { prefs.maximizar = e.target.checked; guardarPrefs(); } }))));
}
const tabla = filas => el('table', {}, ...filas.map(f => el('tr', {}, ...f.map(c => el('td', {}, c)))));
function atajos() {
  dialogo('Atajos de teclado', tabla([['Q W E R', 'Mano, mover, rotar, escalar'], ['Botón derecho + WASD', 'Volar por la escena'], ['Rueda', 'Acercar o alejar'],
    ['F', 'Encuadrar selección'], ['F2', 'Renombrar'], ['Z / X', 'Centro o pivote / global o local'], ['Ctrl+clic', 'Selección múltiple'],
    ['Ctrl+P', 'Jugar o parar'], ['Ctrl+K', 'Buscar acciones y objetos'], ['Jugando: WASD, Espacio, Mayús', 'Moverse, saltar, correr'],
    ['Jugando: Q / G / E', 'Disparar / empujar / usar'], ['Jugando: Esc', 'Pausa y ajustes'], ['Ctrl+P', 'Jugar / parar']]));
}
function guiaScripts() {
  dialogo('Guía de scripts', tabla([['Variables', 'objeto, dt, objetos, personaje, teclas, estado, api'], ['api.registrar(texto)', 'Escribe en la consola'],
    ['api.buscar(nombre)', 'Objeto con ese nombre'], ['api.conEtiqueta(e)', 'Lista de objetos con la etiqueta'], ['api.crear(datos)', 'Crea un objeto'],
    ['api.destruir(o)', 'Elimina un objeto'], ['api.sonido(clip)', 'Reproduce un sonido'], ['api.mensaje(texto, s)', 'Texto en pantalla'],
    ['api.sumar(n) / api.danar(n)', 'Puntos y vida'], ['api.impulsar(o, x, y, z)', 'Lanza un cuerpo dinámico'], ['api.distancia(a, b)', 'Distancia entre objetos'],
    ['api.tiempo', 'Segundos desde que empezó la partida']]));
}
function abrirPaleta() {
  const acciones = [];
  for (const [m, entradas] of Object.entries(menus)) for (const e of entradas()) if (e !== '-') acciones.push([`${m}: ${e[0]}`, e[1], e[2]]);
  for (const o of motor.objetos) acciones.push([`Ir a: ${o.nombre}`, () => { ed.seleccionar(o); ed.escena3d.encuadrar(); }]);
  paleta(acciones);
}

// ---------- Teclado ----------
addEventListener('keydown', e => {
  if (e.code === 'Escape') { cerrarMenu(); return; }
  if (document.querySelector('dialog[open]')) return;
  const ctrl = e.ctrlKey || e.metaKey;
  if (ctrl && e.code === 'KeyS') { e.preventDefault(); e.shiftKey ? ed.guardarComo() : ed.guardarAhora(); return; }
  if (ctrl && e.code === 'KeyK') { e.preventDefault(); abrirPaleta(); return; }
  if (ctrl && e.code === 'KeyP') { e.preventDefault(); e.shiftKey ? ed.pausar() : ed.jugar(); return; }
  if (['INPUT', 'SELECT', 'TEXTAREA'].includes(e.target.tagName) || motor.jugando || ed.escena3d.volando) return;
  if (ctrl) {
    const acciones = { KeyZ: () => ed.deshacer(e.shiftKey ? 1 : -1), KeyY: () => ed.deshacer(1), KeyD: ed.duplicar, KeyC: ed.copiar,
      KeyV: ed.pegar, KeyX: ed.cortar, KeyA: () => ed.seleccionar([...motor.objetos]), KeyG: ed.agrupar };
    if (acciones[e.code]) { e.preventDefault(); acciones[e.code](); }
    return;
  }
  const teclas = { KeyQ: () => ed.usar('mano'), KeyW: () => ed.usar('mover'), KeyE: () => ed.usar('rotar'), KeyR: () => ed.usar('escalar'),
    KeyZ: () => { ed.pivote = ed.pivote === 'centro' ? 'pivote' : 'centro'; ed.escena3d.marcar(); pintarHerramientas(); },
    KeyX: () => { ed.espacio = ed.espacio === 'world' ? 'local' : 'world'; ed.escena3d.marcar(); pintarHerramientas(); },
    KeyF: () => ed.escena3d.encuadrar(), F2: () => ed.renombrar(), Delete: ed.borrar, End: ed.alSuelo, Enter: ed.jugar };
  if (teclas[e.code]) { e.preventDefault(); teclas[e.code](); }
});

// ---------- Arranque ----------
ed.tema(prefs.tema);
ed.escalasRT=(await window.disco?.vulkan?.estado?.().catch(()=>null))?.escalas;
ed.proyecto = montarProyecto(ed);
ed.jerarquia = montarJerarquia(ed);
ed.inspector = montarInspector(ed);
ed.escena3d = montarEscena(ed);
ed.pintarHerramientas = pintarHerramientas;
montarIA(ed);
ed.animador = montarAnimator(ed);
pintarHerramientas();
ed.verCentro('escena');
motor.alEstado = e => { $('hud').textContent = textoHud(e); };
interfazJuego(motor, ed.parar);
motor.alPausar = pintarHerramientas;
motor.alCarga = (n, total) => n < total ? progreso('Cargando modelos', n / total) : finProgreso();
motor.alModelo = o => { ed.escena3d.redibujar(true); if (ed.sel.includes(o)) ed.refrescar(); };

function escenaInicial() {
  motor.cargar({
    version: 3,
    objetos: [],
    archivos: { 'scripts/': '', 'imagenes/': '' }
  });
}

try {
  await elegirProyecto();
  window.disco?.alProgreso((texto, f) => f < 1 ? progreso(texto, f) : finProgreso());
  progreso('Abriendo proyecto'); await pintado();
  const d = await window.disco?.abrir();
  if (d?.escena) motor.cargar({ ...JSON.parse(d.escena), archivos: d.archivos });
  else {
    escenaInicial();
    if (d && Object.keys(d.archivos).length) motor.archivos = d.archivos;
  }
  if (d) $('p-ruta').textContent = d.carpeta;
  abierto = true;
  enviados = new Map(Object.entries(d?.archivos ?? {}));
  if (!motor.cargando) finProgreso();
} catch (e) {
  // Si el proyecto no se puede leer no se guarda nada encima
  motor.registrar('error', 'No se pudo abrir el proyecto: ' + e.message);
}
ed.proyecto.pintar();
ed.refrescar();
ed.reiniciarHistorial();
ed.escena3d.iniciar();
// Cada 2 s en proyectos pequeños; en grandes se espacia para que no dé tirones
const autoguardar = async () => {
  if (!motor.arrastrando && !ed.importando) await ed.guardar();
  setTimeout(autoguardar, Math.min(30000, Math.max(2000, coste * 150)));
};
setTimeout(autoguardar, 2000);
addEventListener('beforeunload', () => { ed.parar(); ed.guardar(); });
window.glados = ed;
