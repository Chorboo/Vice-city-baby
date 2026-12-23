// Panel inferior: explorador del proyecto, editor de código, consola y rendimiento.
import { esImagen, esModelo, esAudio } from '../runtime.js';
import { $, el, boton, icono, menu, pedir, confirmar } from './ui.js';

const camposMaterial = ['color', 'textura', 'imagenData', 'repetir', 'texX', 'texY', 'texGiro', 'rugosidad', 'metalico', 'opacidad', 'emision', 'brilloEmision', 'barniz', 'transmision', 'ior', 'iridiscencia', 'terciopelo', 'relieve', 'alambre', 'facetado'];

export function montarProyecto(ed) {
  const { motor } = ed;
  let carpeta = '', elegido = '', abierto = '';
  const api = { limpiarAlJugar: true };
  const archivos = () => motor.archivos;

  // ----- Pestañas -----
  let actual = 'proyecto';
  api.pestana = p => {
    actual = p;
    for (const id of ['proyecto', 'consola', 'rendimiento', 'animator']) $(id).hidden = id !== p;
    const errores = mensajes.filter(m => m.tipo === 'error').length;
    $('t-abajo').replaceChildren(...[['proyecto', 'Proyecto', 'carpeta'], ['consola', 'Consola' + (errores ? ` (${errores})` : ''), 'script'], ['rendimiento', 'Rendimiento', 'rejilla'], ['animator', 'Animator', 'jugar']]
      .map(([id, t, i]) => el('span', { class: 'pestana' + (id === p ? ' activa' : ''), onclick: () => api.pestana(id) }, icono(i), t)));
    if (p === 'consola') pintarConsola();
  };

  // ----- Consola -----
  const mensajes = [], filtros = { info: true, aviso: true, error: true };
  let agrupar = false;
  const filtroTexto = el('input', { type: 'search', placeholder: 'Filtrar mensajes', oninput: () => pintarConsola() });
  api.limpiar = () => { mensajes.length = 0; api.pestana(actual); pintarConsola(); };
  const interruptor = (texto, activo, cambiar) => {
    const b = boton(texto, () => { b.classList.toggle('activo', cambiar()); pintarConsola(); });
    b.classList.toggle('activo', activo);
    return b;
  };
  $('b-consola').append(boton('Limpiar', api.limpiar), interruptor('Agrupar', false, () => agrupar = !agrupar),
    interruptor('Limpiar al jugar', true, () => api.limpiarAlJugar = !api.limpiarAlJugar), filtroTexto,
    interruptor('Información', true, () => filtros.info = !filtros.info), interruptor('Avisos', true, () => filtros.aviso = !filtros.aviso),
    interruptor('Errores', true, () => filtros.error = !filtros.error));
  api.registrar = (tipo, texto) => {
    mensajes.push({ tipo, texto: String(texto), hora: new Date().toLocaleTimeString() });
    if (mensajes.length > 500) mensajes.shift();
    ed.avisar(String(texto));
    api.pestana(actual);
  };
  function pintarConsola() {
    const q = filtroTexto.value.toLowerCase();
    let lista = mensajes.filter(m => filtros[m.tipo] && m.texto.toLowerCase().includes(q));
    if (agrupar) {
      const grupos = new Map();
      for (const m of lista) { const k = m.tipo + m.texto; grupos.set(k, { ...m, veces: (grupos.get(k)?.veces ?? 0) + 1 }); }
      lista = [...grupos.values()];
    }
    $('mensajes').replaceChildren(...lista.map(m => el('div', { class: 'mensaje ' + (m.tipo === 'aviso' ? 'aviso-c' : m.tipo) },
      el('span', { class: 'hora' }, m.hora), el('span', {}, m.texto), m.veces > 1 ? el('span', { class: 'veces' }, String(m.veces)) : null)));
    $('mensajes').scrollTop = $('mensajes').scrollHeight;
  }

  // ----- Archivos -----
  api.rutaLibre = (base, ext) => {
    let ruta = base + ext, i = 1;
    while (archivos()[ruta] !== undefined) ruta = `${base} ${++i}${ext}`;
    return ruta;
  };
  const limpio = n => n?.replace(/[\\/:*?"<>|]/g, '-').replace(/^\.+/, '');
  const carpetaDe = r => r.replace(/\/$/, '').replace(/[^/]*$/, '');
  const nombreDe = r => r.replace(/\/$/, '').split('/').pop();
  const tipoDe = r => r.endsWith('/') ? 'carpeta' : r.endsWith('.js') ? 'script' : r.endsWith('.mat.json') ? 'material' : r.endsWith('.prefab.json') ? 'prefab'
    : r.endsWith('.escena.json') ? 'escena' : esModelo(r) ? 'cubo' : esAudio(r) ? 'audio' : 'archivo';
  const escribir = (ruta, texto) => {
    const dir = carpetaDe(ruta);
    for (let i = dir.indexOf('/'); i >= 0; i = dir.indexOf('/', i + 1)) archivos()[dir.slice(0, i + 1)] ??= '';
    archivos()[ruta] = texto;
    pintar();
  };

  async function nuevo(tipo) {
    const n = limpio(await pedir('Nombre de ' + { carpeta: 'la carpeta', script: 'el script', texto: 'el texto' }[tipo]));
    if (!n) return;
    if (tipo === 'carpeta') escribir(carpeta + n + '/', '');
    else {
      const ext = tipo === 'script' ? '.js' : '.txt';
      const ruta = api.rutaLibre(carpeta + n.replace(new RegExp('\\' + ext + '$'), ''), ext);
      escribir(ruta, tipo === 'script' ? '// Variables: dt, objetos, personaje, teclas, estado, api\n' : '');
      api.editar(ruta);
    }
  }
  api.crearPrefab = async () => {
    if (!ed.sel.length) return ed.avisar('Selecciona los objetos del prefab');
    const n = limpio(await pedir('Nombre del prefab', ed.activo.nombre));
    if (n) escribir(api.rutaLibre('prefabs/' + n, '.prefab.json'), JSON.stringify(ed.descendientes(ed.sel).map(ed.datosDe), null, 1));
  };
  api.crearMaterial = async () => {
    const o = ed.activo;
    if (!o) return ed.avisar('Selecciona un objeto');
    const n = limpio(await pedir('Nombre del material', o.nombre));
    if (n) escribir(api.rutaLibre('materiales/' + n, '.mat.json'), JSON.stringify(Object.fromEntries(camposMaterial.map(k => [k, o[k]])), null, 1));
  };
  api.guardarEscena = async () => {
    const n = limpio(await pedir('Nombre de la escena', 'Escena 1'));
    if (n) escribir(`escenas/${n}.escena.json`, motor.serializar(false));
  };
  async function cargarEscena(ruta) {
    if (!await confirmar('Se sustituirá la escena actual por ' + nombreDe(ruta))) return;
    ed.parar();
    try { motor.cargar(archivos()[ruta]); ed.sel = []; ed.refrescar(); ed.anotar('Cargar escena'); }
    catch (e) { api.registrar('error', 'Escena no válida: ' + e.message); }
  }
  api.aplicarImagen = (ruta, lista) => {
    if (!lista.length) return ed.avisar('Selecciona primero un objeto');
    for (const o of lista) { Object.assign(o, { imagenData: archivos()[ruta], textura: 'imagen', color: '#ffffff' }); motor.aplicarAspecto(o); }
    ed.seleccionar(lista);
    ed.anotar('Aplicar imagen');
  };
  // Arrastrar o usar un recurso sobre la escena o sobre un objeto
  api.soltarEnEscena = (ruta, objetivo = null, mapa = false, punto = ed.escena3d.centro()) => {
    try {
      if (esImagen(ruta)) return api.aplicarImagen(ruta, objetivo ? [objetivo] : ed.sel);
      if (ruta.endsWith('.escena.json')) return cargarEscena(ruta);
      if (ruta.endsWith('.mat.json')) {
        const lista = objetivo ? [objetivo] : ed.sel;
        if (!lista.length) return ed.avisar('Arrastra el material sobre un objeto');
        const m = JSON.parse(archivos()[ruta]);
        for (const o of lista) { for (const k of camposMaterial) if (k in m) o[k] = m[k]; motor.aplicarAspecto(o); }
        ed.seleccionar(lista);
      } else if (ruta.endsWith('.prefab.json')) {
        const d = JSON.parse(archivos()[ruta]);
        const dx = punto.x - d[0].x, dz = punto.z - d[0].z;
        ed.pegarDatos(d.map(o => ({ ...o, z: o.z + dz })), dx);
      } else if (esModelo(ruta)) {
        if (mapa || !/\.(glb|gltf|fbx)$/i.test(ruta)) return ed.separar(ruta, punto);
        const o = motor.crear({ nombre: ed.nombreLibre(nombreDe(ruta)), modelo: ruta, mapa:false, solido:true, colision:'caja', x: punto.x, z: punto.z, nuevo: true });
        if (o) ed.seleccionar(o);
      } else if (ruta.endsWith('.js')) {
        const lista = objetivo ? [objetivo] : ed.sel;
        if (!lista.length) return ed.avisar('Arrastra el script sobre un objeto');
        lista.forEach(o => { if (!o.scripts.includes(ruta)) o.scripts.push(ruta); });
        ed.seleccionar(lista);
      } else if (esAudio(ruta)) {
        const lista = objetivo ? [objetivo] : ed.sel;
        lista.forEach(o => o.audio = { clip: ruta, volumen: 0.7, bucle: false, alIniciar: false, alTocar: true });
        ed.seleccionar(lista);
      } else return;
      ed.anotar('Usar ' + nombreDe(ruta));
    } catch (e) { api.registrar('error', 'No se pudo usar ' + ruta + ': ' + e.message); }
  };

  api.importar = lista => {
    for (const f of lista) {
      if (!/\.(png|jpe?g|gif|webp|svg|js|txt|json|glb|gltf|obj|fbx|stl|mp3|wav|ogg|m4a)$/i.test(f.name)) { api.registrar('aviso', 'Tipo no admitido: ' + f.name); continue; }
      if (f.name === 'proyecto.json') { api.registrar('aviso', 'proyecto.json está reservado'); continue; }
      const binario = esImagen(f.name) || esAudio(f.name) || /\.(glb|fbx|stl)$/i.test(f.name);
      const r = new FileReader();
      r.onprogress = e => ed.progreso('Importando ' + f.name, e.loaded / e.total);
      r.onloadend = () => ed.finProgreso();
      r.onload = () => { escribir(carpeta + f.name, r.result); api.registrar('info', 'Importado ' + f.name); };
      binario ? r.readAsDataURL(f) : r.readAsText(f);
    }
  };

  async function renombrar(ruta) {
    const viejo = nombreDe(ruta);
    const ext = ruta.endsWith('/') ? '' : viejo.match(/(\.(mat|prefab|escena))?\.[^.]*$/)?.[0] ?? '';
    const n = limpio(await pedir('Nuevo nombre', viejo.slice(0, viejo.length - ext.length)));
    const nueva = n && carpetaDe(ruta) + n + (ext || (ruta.endsWith('/') ? '/' : ''));
    if (!n || nueva === ruta || archivos()[nueva] !== undefined) return;
    const todo = archivos();
    const mover = Object.keys(todo).filter(k => k === ruta || (ruta.endsWith('/') && k.startsWith(ruta)));
    for (const k of mover) {
      const d = nueva + k.slice(ruta.length);
      todo[d] = todo[k]; delete todo[k];
      for (const o of motor.objetos) {
        o.scripts = o.scripts.map(s => s === k ? d : s);
        if (o.modelo === k) o.modelo = d;
        if (o.audio?.clip === k) o.audio.clip = d;
      }
      for (const g of ['sueloImg', 'cieloImg']) if (motor.ajustes.graficos[g] === k) motor.ajustes.graficos[g] = d;
      if (abierto === k) abierto = d;
    }
    if (carpeta.startsWith(ruta)) carpeta = nueva + carpeta.slice(ruta.length);
    elegido = nueva;
    pintar(); ed.verArchivo(nueva.endsWith('/') ? null : nueva); ed.anotar('Renombrar archivo');
  }
  async function borrar(ruta) {
    if (!await confirmar(`Se borrará "${nombreDe(ruta)}" del proyecto y de la carpeta del disco.`)) return;
    for (const k of Object.keys(archivos())) if (k === ruta || (ruta.endsWith('/') && k.startsWith(ruta))) delete archivos()[k];
    if (carpeta.startsWith(ruta)) carpeta = carpetaDe(ruta);
    if (abierto && archivos()[abierto] === undefined) api.editar('');
    elegido = '';
    pintar(); ed.verArchivo(null);
  }
  function duplicar(ruta) {
    const ext = nombreDe(ruta).match(/(\.(mat|prefab|escena))?\.[^.]*$/)?.[0] ?? '';
    escribir(api.rutaLibre(ruta.slice(0, ruta.length - ext.length), ext), archivos()[ruta]);
  }

  const opciones = ruta => [
    ...(ruta.endsWith('/') ? [['Abrir', () => { carpeta = ruta; pintar(); }]] : [
      ['Usar en la escena', () => api.soltarEnEscena(ruta)],
      ...(esModelo(ruta) ? [['Separar en piezas de mapa',()=>api.soltarEnEscena(ruta,null,true)]] : []),
      ...(!esImagen(ruta) && !esAudio(ruta) && !archivos()[ruta].startsWith('data:') ? [['Editar', () => api.editar(ruta)]] : []),
      ['Duplicar', () => duplicar(ruta)],
      ['Descargar', () => ed.descargar(nombreDe(ruta), archivos()[ruta], 'text/plain')]]),
    ['Renombrar', () => renombrar(ruta)], ['Borrar', () => borrar(ruta)]];
  const opcionesCrear = () => [['Carpeta', () => nuevo('carpeta')], ['Script', () => nuevo('script')], ['Texto', () => nuevo('texto')], '-',
    ['Material desde la selección', api.crearMaterial], ['Prefab desde la selección', api.crearPrefab], ['Escena actual', api.guardarEscena]];

  const buscar = el('input', { type: 'search', placeholder: 'Buscar en el proyecto', oninput: () => pintar() });
  const tamano = el('input', { type: 'range', min: 24, max: 128, value: 56, title: 'Tamaño de las miniaturas', style: 'width:90px',
    oninput: e => { $('fichas').style.setProperty('--tam', e.target.value + 'px'); $('fichas').classList.toggle('lista', +e.target.value < 30); } });
  $('b-proyecto').append(boton('Crear', e => menu(e.clientX, e.clientY, opcionesCrear()), { ico: 'mas' }), boton('Importar', () => ed.importarArchivos()), buscar, tamano);
  $('fichas').style.setProperty('--tam', '56px');
  $('fichas').oncontextmenu = e => { e.preventDefault(); menu(e.clientX, e.clientY, opcionesCrear()); };

  function pintar() {
    const todo = archivos();
    if (carpeta && todo[carpeta] === undefined) carpeta = '';
    const dirs = ['', ...Object.keys(todo).filter(n => n.endsWith('/')).sort()];
    $('carpetas').replaceChildren(...dirs.map(d => el('div', { class: 'fila' + (d === carpeta ? ' sel' : ''), style: `padding-left:${6 + (d.split('/').length - 1) * 12}px`,
      onclick: () => { carpeta = d; buscar.value = ''; pintar(); },
      oncontextmenu: e => { if (d) { e.preventDefault(); menu(e.clientX, e.clientY, opciones(d)); } } },
    icono('carpeta'), el('span', { class: 'nombre' }, d ? nombreDe(d) : 'Proyecto'))));
    const partes = carpeta.split('/').filter(Boolean);
    $('migas').replaceChildren(el('span', { onclick: () => { carpeta = ''; pintar(); } }, 'Proyecto'),
      ...partes.flatMap((p, i) => [' \u203A ', el('span', { onclick: () => { carpeta = partes.slice(0, i + 1).join('/') + '/'; pintar(); } }, p)]));
    const q = buscar.value.toLowerCase();
    const lista = Object.keys(todo).filter(n => q ? nombreDe(n).toLowerCase().includes(q) : carpetaDe(n) === carpeta)
      .sort((a, b) => b.endsWith('/') - a.endsWith('/') || a.localeCompare(b));
    $('fichas').replaceChildren(...lista.map(n => el('div', { class: 'ficha' + (n === elegido ? ' sel' : ''), title: n, draggable: !n.endsWith('/'),
      onclick: e => {
        elegido = n;
        for (const f of $('fichas').children) f.classList.remove('sel');
        e.currentTarget.classList.add('sel');
        if (!n.endsWith('/')) ed.verArchivo(n);
      },
      ondblclick: () => {
        if (n.endsWith('/')) { carpeta = n; buscar.value = ''; pintar(); }
        else if (n.endsWith('.escena.json') || n.endsWith('.prefab.json') || esModelo(n)) api.soltarEnEscena(n);
        else if (!esImagen(n) && !esAudio(n)) api.editar(n);
      },
      oncontextmenu: e => { e.preventDefault(); e.stopPropagation(); menu(e.clientX, e.clientY, opciones(n)); },
      ondragstart: e => e.dataTransfer.setData('glados/archivo', n) },
    el('div', { class: 'miniatura' }, esImagen(n) ? el('img', { src: todo[n], draggable: false }) : icono(tipoDe(n))),
    el('span', {}, nombreDe(n)))));
  }

  // ----- Editor de código -----
  const texto = $('texto'), estado = el('span', {});
  const lineas = () => { $('lineas').textContent = texto.value.split('\n').map((_, i) => i + 1).join('\n'); $('lineas').scrollTop = texto.scrollTop; };
  const comprobar = () => {
    if (!abierto.endsWith('.js') && !abierto.endsWith('.json')) return estado.textContent = '';
    try {
      abierto.endsWith('.json') ? JSON.parse(texto.value) : new Function('objeto', 'dt', 'objetos', 'personaje', 'teclas', 'estado', 'api', texto.value);
      estado.textContent = 'Sin errores de sintaxis';
    } catch (e) { estado.textContent = 'Error: ' + e.message; }
  };
  const nombreAbierto = el('strong', {}, 'Ningún archivo abierto');
  $('b-codigo').append(nombreAbierto, el('span', { class: 'hueco' }), estado, boton('Guardar', () => ed.guardar()));
  api.editar = ruta => {
    abierto = archivos()[ruta] === undefined ? '' : ruta;
    nombreAbierto.textContent = abierto || 'Ningún archivo abierto';
    texto.value = abierto ? archivos()[abierto] : '';
    texto.disabled = !abierto;
    lineas(); comprobar();
    if (abierto) { ed.verCentro('codigo'); texto.focus(); }
  };
  texto.oninput = () => { if (abierto) archivos()[abierto] = texto.value; lineas(); comprobar(); };
  texto.onscroll = () => $('lineas').scrollTop = texto.scrollTop;
  texto.onkeydown = e => {
    if (e.key === 'Tab') { e.preventDefault(); texto.setRangeText('  ', texto.selectionStart, texto.selectionEnd, 'end'); texto.oninput(); }
    if (e.key === 'Enter') {
      e.preventDefault();
      const antes = texto.value.slice(0, texto.selectionStart).split('\n').pop();
      const sangria = antes.match(/^\s*/)[0] + (/[{(\[]\s*$/.test(antes) ? '  ' : '');
      texto.setRangeText('\n' + sangria, texto.selectionStart, texto.selectionEnd, 'end'); texto.oninput();
    }
  };
  texto.disabled = true;

  // ----- Archivos arrastrados desde el sistema -----
  addEventListener('dragover', e => { if (e.dataTransfer.types.includes('Files')) e.preventDefault(); });
  addEventListener('drop', e => { if (e.dataTransfer.files.length) { e.preventDefault(); api.importar([...e.dataTransfer.files]); } });

  api.pintar = () => { pintar(); api.editar(abierto); if (ed.vistaCentro === 'codigo') ed.verCentro('codigo'); };
  api.pestana('proyecto');
  return api;
}
