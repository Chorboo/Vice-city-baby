// Panel Inspector: propiedades del objeto, de varios objetos, de un archivo o de la escena.
import { formas, comportamientos, texturas, componentesNuevos, porDefecto, tonos, esImagen, esModelo, esAudio } from '../runtime.js';
import { $, el, boton, menu, pedir, campo, vector, componente } from './ui.js';

const capas = ['Default', 'Entorno', 'Jugabilidad', 'Luces', 'Efectos'];
const materiales = {
  'Plástico': { rugosidad: 0.4, metalico: 0, opacidad: 1, transmision: 0, barniz: 0.3 },
  'Metal pulido': { rugosidad: 0.1, metalico: 1, opacidad: 1, transmision: 0 },
  'Metal rugoso': { rugosidad: 0.6, metalico: 0.9, opacidad: 1, transmision: 0 },
  'Cristal': { rugosidad: 0.05, metalico: 0, transmision: 1, ior: 1.5 },
  'Goma': { rugosidad: 0.95, metalico: 0, transmision: 0 },
  'Pintura de coche': { rugosidad: 0.35, metalico: 0.6, barniz: 1 },
  'Holograma': { opacidad: 0.45, iridiscencia: 1, alambre: false, emision: '#224488' }
};
const claves = {
  Transformar: ['x', 'y', 'z', 'rot', 'ancho', 'alto', 'fondo'],
  Malla: ['forma', 'visible', 'sombra', 'facetado', 'alambre'],
  Material: ['color', 'textura', 'repetir', 'texX', 'texY', 'texGiro', 'rugosidad', 'metalico', 'opacidad', 'emision', 'brilloEmision', 'barniz', 'transmision', 'ior', 'iridiscencia', 'terciopelo', 'relieve'],
  'Cuerpo físico': ['dinamico', 'solido', 'gravedad', 'rebote', 'friccion', 'masa'],
  'Comportamiento': ['comportamiento', 'velocidad', 'alcance', 'dano', 'fuerza', 'puntos', 'destino', 'mensaje', 'requisito'],
  Luz: ['luz', 'colorLuz', 'alcanceLuz'],
  'Movimiento automático': ['giroX', 'giroY', 'giroZ', 'vaivenX', 'vaivenY', 'vaivenZ', 'ritmo']
};

export function montarInspector(ed) {
  const { motor } = ed;
  let bloqueado = null, portapapeles = {};

  $('t-inspector').append(el('span', { class: 'pestana activa' }, 'Inspector'), el('span', { class: 'hueco', style: 'flex:1' }),
    boton('', () => { bloqueado = bloqueado ? null : ed.activo; pintar(); }, { ico: 'candado', titulo: 'Fijar el inspector en este objeto' }));

  const objetivos = () => bloqueado && motor.objetos.includes(bloqueado) ? [bloqueado] : ed.sel;
  const aplicar = o => { motor.aplicarFisica(o); motor.aplicarAspecto(o); };
  const cambiado = nombre => () => { ed.anotar(nombre); ed.escena3d.marcar(); };
  const redibujar = nombre => () => { ed.anotar(nombre); ed.refrescar(); };

  // Con varios objetos, cada cambio se aplica a todos
  function crearCampo(lista, nombre, tipo, clave, op, despues = aplicar) {
    const ultimo = lista.at(-1);
    return campo(nombre, tipo, () => ultimo[clave], v => lista.forEach(o => { o[clave] = v; despues(o); }), cambiado(nombre), op);
  }

  function opcionesComponente(o, titulo, quitar) {
    const ks = claves[titulo] ?? [];
    const copiar = x => JSON.parse(JSON.stringify(x));
    const poner = origen => { for (const k of ks) if (k in origen) o[k] = copiar(origen[k]); motor.cambiarForma(o, o.forma); redibujar('Restablecer ' + titulo)(); };
    const lista = [];
    if (ks.length) lista.push(['Restablecer', () => poner({ ...porDefecto(), y: o.alto / 2 })],
      ['Copiar valores', () => { portapapeles[titulo] = copiar(Object.fromEntries(ks.map(k => [k, o[k]]))); }],
      ['Pegar valores', () => portapapeles[titulo] && poner(portapapeles[titulo])]);
    if (quitar) lista.push(['Quitar componente', () => { quitar(); redibujar('Quitar ' + titulo)(); }]);
    return lista;
  }

  const anadibles = o => [
    ['Cuerpo físico dinámico', () => { o.dinamico = true; o.solido = true; }],
    ['Luz', () => { o.luz = 15; }],
    ['Partículas', () => { o.particulas ??= componentesNuevos.particulas(); motor.montarParticulas(o); }],
    ['Fuente de audio', () => { o.audio ??= componentesNuevos.audio(); }],
    ['Rótulo 3D', () => { o.rotulo ??= componentesNuevos.rotulo(); motor.montarRotulo(o); }],
    ['Generador', () => { o.generador ??= componentesNuevos.generador(); }],
    ['Girar', () => { o.giroY = 1.5; }],
    ['Vaivén', () => { o.vaivenY = 1; }],
    ['Tiempo de vida', () => { o.vidaUtil = 5; }],
    ...comportamientos.slice(3).map(c => ['Comportamiento: ' + c, () => { o.comportamiento = c; }]),
    ['Script nuevo', async () => {
      const n = await pedir('Nombre del script', o.nombre.replace(/[^\p{L}\p{N}]/gu, '_'));
      if (!n) return;
      const ruta = ed.proyecto.rutaLibre('scripts/' + n.replaceAll('/', '-').replace(/\.js$/, ''), '.js');
      motor.archivos['scripts/'] ??= '';
      motor.archivos[ruta] = '// Variables: objeto, dt, objetos, personaje, teclas, estado, api\nobjeto.malla.rotation.y += dt;\n';
      o.scripts.push(ruta);
      ed.proyecto.pintar(); ed.proyecto.editar(ruta); ed.refrescar(); ed.anotar('Añadir script');
    }]
  ];
  const anadir = (lista, f) => async () => {
    for (const o of lista) { await f(o); aplicar(o); }
    redibujar('Añadir componente')();
  };
  const menuComponentes = () => {
    const lista = objetivos();
    if (!lista.length) return [['Selecciona un objeto primero', () => {}]];
    return anadibles(lista[0]).map(([t], i) => [t, anadir(lista, o => anadibles(o)[i][1]())]);
  };

  function cabecera(lista) {
    const o = lista.at(-1), varios = lista.length > 1;
    const chk = (texto, clave) => el('label', {}, el('input', { type: 'checkbox', checked: o[clave],
      onchange: e => { lista.forEach(x => { x[clave] = e.target.checked; aplicar(x); }); redibujar(texto)(); } }), texto);
    return el('div', { class: 'cabecera-objeto' },
      chk('', 'activo'), el('span', {}, varios ? `${lista.length} objetos` : ''),
      el('input', { type: 'text', value: varios ? '' : o.nombre, disabled: varios, placeholder: 'Selección múltiple',
        onchange: e => { o.nombre = e.target.value.trim() || o.nombre; redibujar('Renombrar')(); } }),
      chk('Estático', 'estatico'),
      el('div', { class: 'dos' },
        el('span', {}, 'Etiqueta'), el('input', { type: 'text', value: o.etiqueta, onchange: e => { lista.forEach(x => x.etiqueta = e.target.value); cambiado('Etiqueta')(); } }),
        el('span', {}, 'Capa'), (() => {
          const s = el('select', { onchange: e => { lista.forEach(x => x.capa = e.target.value); cambiado('Capa')(); } }, ...capas.map(c => el('option', {}, c)));
          s.value = o.capa;
          return s;
        })()));
  }

  function objeto(lista) {
    const o = lista.at(-1);
    if (motor.esFijo(o)) return ajuste(o.tipo === 'jugador' ? 'Jugador' : 'Cámara');
    const n = (nombre, clave, min, max, paso = 0.1, despues) => crearCampo(lista, nombre, 'numero', clave, { min, max, paso }, despues);
    const r = (nombre, clave, min, max, paso = 0.05) => crearCampo(lista, nombre, 'rango', clave, { min, max, paso });
    const c = (nombre, clave) => crearCampo(lista, nombre, 'color', clave);
    const b = (nombre, clave) => crearCampo(lista, nombre, 'booleano', clave);
    const comp = (titulo, filas, ico, quitar, extra = {}) => componente(titulo, filas, { ico, opciones: opcionesComponente(o, titulo, quitar), ...extra });
    const sobre = (dato, nombre, tipo, clave, op, despues = () => {}) =>
      campo(nombre, tipo, () => o[dato][clave], v => { o[dato][clave] = v; despues(o); }, cambiado(nombre), op);

    const partes = [cabecera(lista)];
    const ejes = (nombre, ks, escala = 1, min) => vector(nombre, ['X', 'Y', 'Z'],
      k => (ks ? o[ks[k]] : o.rot[k]) * escala,
      (k, v) => lista.forEach(x => {
        if (x.bloqueado) return;
        if (ks) x[ks[k]] = v; else { x.rot = [...x.rot]; x.rot[k] = v / escala; }
        aplicar(x);
      }), cambiado(nombre), { min, paso: ks ? 0.05 : 1 });
    partes.push(comp('Transformar', [ejes('Posición', ['x', 'y', 'z']), ejes('Rotación', null, 180 / Math.PI), ejes('Escala', ['ancho', 'alto', 'fondo'], 1, 0.01)], 'mover'));
    partes.push(comp('Malla', [
      campo('Forma', 'lista', () => o.forma, v => lista.forEach(x => motor.cambiarForma(x, v)), cambiado('Forma'), { opciones: Object.keys(formas) }),
      campo('Colisión', 'lista', () => o.colision, v => lista.forEach(x => { x.colision = v; aplicar(x); }), cambiado('Colisión'), { opciones: ['auto', 'malla', 'caja'] }),
      o.modelo && o.pieza < 0 ? boton('Separar en piezas', () => ed.separar(o.modelo, null, o)) : null,
      b('Visible', 'visible'), b('Proyecta sombras', 'sombra'), b('Facetado', 'facetado'), b('Alambre', 'alambre'),
      o.modelo ? el('div', { class: 'campo' }, el('label', {}, 'Modelo'), el('span', {}, o.modelo)) : null
    ], 'cubo'));

    const imagenes = Object.keys(motor.archivos).filter(esImagen);
    partes.push(comp('Material', [
      campo('Preajuste', 'lista', () => '', v => { if (v) lista.forEach(x => { Object.assign(x, materiales[v]); aplicar(x); }); }, redibujar('Preajuste'), { opciones: ['', ...Object.keys(materiales)] }),
      c('Color', 'color'),
      campo('Textura', 'lista', () => o.textura, v => lista.forEach(x => { x.textura = v; aplicar(x); }), cambiado('Textura'), { opciones: texturas }),
      campo('Imagen', 'lista', () => '', v => { if (v) lista.forEach(x => { x.imagenData = motor.archivos[v]; x.textura = 'imagen'; x.color = '#ffffff'; aplicar(x); }); }, redibujar('Imagen'), { opciones: ['', ...imagenes] }),
      n('Repetición', 'repetir', 0.1, 64), n('Desplazar X', 'texX', -10, 10, 0.01), n('Desplazar Y', 'texY', -10, 10, 0.01), r('Girar textura', 'texGiro', 0, 6.28),
      r('Rugosidad', 'rugosidad', 0, 1), r('Metálico', 'metalico', 0, 1), r('Opacidad', 'opacidad', 0.05, 1),
      c('Emisión', 'emision'), r('Fuerza de emisión', 'brilloEmision', 0, 10), r('Barniz', 'barniz', 0, 1), r('Transmisión', 'transmision', 0, 1),
      r('Refracción', 'ior', 1, 2.3), r('Iridiscencia', 'iridiscencia', 0, 1), r('Terciopelo', 'terciopelo', 0, 1), r('Relieve', 'relieve', 0, 10, 0.1)
    ], 'material'));

    partes.push(comp('Cuerpo físico', [b('Dinámico', 'dinamico'), n('Gravedad', 'gravedad', -3, 5), r('Rebote', 'rebote', 0, 0.95), n('Fricción', 'friccion', 0, 40, 0.5), n('Masa', 'masa', 0.1, 100, 0.5)], 'cubo',
      null, { activo: o.solido, alActivar: v => { lista.forEach(x => { x.solido = v; aplicar(x); }); redibujar('Colisión')(); } }));

    const extras = { enemigo: ['velocidad', 'alcance', 'dano'], peligro: ['dano'], curacion: ['dano'], girar: ['velocidad'], flotar: ['velocidad'], moneda: ['velocidad', 'puntos'],
      trampolin: ['fuerza'], acelerador: ['fuerza'], teletransporte: ['destino'], puerta: ['requisito', 'velocidad'], mensaje: ['mensaje'] };
    const textos = { velocidad: 'Velocidad', alcance: 'Radio de detección', dano: o.comportamiento === 'curacion' ? 'Vida que cura' : 'Daño por segundo', fuerza: 'Fuerza', puntos: 'Puntos', requisito: 'Puntos para abrir' };
    partes.push(comp('Comportamiento', [
      campo('Tipo', 'lista', () => o.comportamiento, v => lista.forEach(x => x.comportamiento = v), redibujar('Comportamiento'), { opciones: comportamientos }),
      ...(extras[o.comportamiento] ?? []).map(k => k === 'destino' ? crearCampo(lista, 'Destino', 'lista', k, { opciones: ['', ...motor.objetos.filter(x => x !== o).map(x => x.nombre)] })
        : k === 'mensaje' ? crearCampo(lista, 'Texto', 'texto', k) : n(textos[k], k, 0, 1000, 0.5))
    ], 'jugar', o.comportamiento !== 'ninguno' ? () => lista.forEach(x => x.comportamiento = 'ninguno') : null));

    if (o.luz) partes.push(comp('Luz', [r('Intensidad', 'luz', 0, 100, 1), c('Color', 'colorLuz'), n('Alcance (0 sin límite)', 'alcanceLuz', 0, 200, 1)], 'luz',
      () => { o.luz = 0; aplicar(o); }));
    if (o.particulas) partes.push(comp('Partículas', [
      sobre('particulas', 'Cantidad', 'numero', 'cantidad', { min: 1, max: 2000, paso: 1 }, motor.montarParticulas),
      sobre('particulas', 'Color', 'color', 'color', {}, motor.montarParticulas),
      sobre('particulas', 'Tamaño', 'numero', 'tamano', { min: 0.01, max: 5, paso: 0.01 }, motor.montarParticulas),
      sobre('particulas', 'Duración', 'numero', 'vida', { min: 0.1, max: 20 }),
      sobre('particulas', 'Velocidad', 'numero', 'velocidad', { min: 0, max: 50 }),
      sobre('particulas', 'Dispersión', 'numero', 'dispersion', { min: 0, max: 5 }),
      sobre('particulas', 'Gravedad', 'numero', 'gravedad', { min: -30, max: 30 })
    ], 'sol', () => { o.particulas = null; motor.montarParticulas(o); }));
    if (o.audio) partes.push(comp('Fuente de audio', [
      sobre('audio', 'Sonido', 'lista', 'clip', { opciones: [...motor.sonidos, ...Object.keys(motor.archivos).filter(esAudio)] }),
      sobre('audio', 'Volumen', 'rango', 'volumen', { min: 0, max: 1 }), sobre('audio', 'En bucle', 'booleano', 'bucle'),
      sobre('audio', 'Al empezar', 'booleano', 'alIniciar'), sobre('audio', 'Al tocarlo', 'booleano', 'alTocar'),
      boton('Probar sonido', () => motor.sonar(o.audio.clip, o.audio.volumen))
    ], 'audio', () => { o.audio = null; }));
    if (o.rotulo) partes.push(comp('Rótulo 3D', [
      sobre('rotulo', 'Texto', 'texto', 'texto', {}, motor.montarRotulo), sobre('rotulo', 'Color', 'color', 'color', {}, motor.montarRotulo),
      sobre('rotulo', 'Tamaño', 'numero', 'tamano', { min: 0.1, max: 20 }), sobre('rotulo', 'Altura', 'numero', 'altura', { min: -10, max: 20 })
    ], 'script', () => { o.rotulo = null; motor.montarRotulo(o); }));
    if (o.generador) partes.push(comp('Generador', [
      sobre('generador', 'Intervalo (s)', 'numero', 'intervalo', { min: 0.1, max: 60 }),
      sobre('generador', 'Máximo vivos', 'numero', 'maximo', { min: 1, max: 100, paso: 1 }),
      sobre('generador', 'Impulso', 'numero', 'impulso', { min: 0, max: 40 })
    ], 'mas', () => { o.generador = null; }));
    const mov = ['giroX', 'giroY', 'giroZ', 'vaivenX', 'vaivenY', 'vaivenZ'];
    if (mov.some(k => o[k])) partes.push(comp('Movimiento automático', [ejes('Giro', ['giroX', 'giroY', 'giroZ']), ejes('Vaivén', ['vaivenX', 'vaivenY', 'vaivenZ']), n('Ritmo', 'ritmo', 0, 10)], 'rotar',
      () => mov.forEach(k => o[k] = 0)));
    if (o.vidaUtil) partes.push(comp('Tiempo de vida', [n('Segundos', 'vidaUtil', 0, 3600, 0.5)], 'paso', () => { o.vidaUtil = 0; }));

    for (const ruta of o.scripts) partes.push(comp('Script: ' + ruta.split('/').pop(), [
      el('div', {}, boton('Editar', () => ed.proyecto.editar(ruta)), ' ', motor.archivos[ruta] === undefined ? 'El archivo ya no existe' : ruta)
    ], 'script', () => { o.scripts = o.scripts.filter(x => x !== ruta); }));

    const props = Object.keys(o.props).map(k => {
      const v = o.props[k];
      const t = typeof v === 'number' ? 'numero' : typeof v === 'boolean' ? 'booleano' : /^#[0-9a-f]{6}$/i.test(v) ? 'color' : 'texto';
      const fila = campo(k, t, () => o.props[k], x => o.props[k] = x, cambiado(k));
      fila.firstChild.oncontextmenu = e => { e.preventDefault(); menu(e.clientX, e.clientY, [['Quitar propiedad', () => { delete o.props[k]; redibujar('Quitar propiedad')(); }]]); };
      return fila;
    });
    partes.push(componente('Propiedades propias', [...props,
      boton('Añadir propiedad', e => menu(e.clientX, e.clientY, [['Número', 0], ['Texto', ''], ['Sí o no', false], ['Color', '#ffffff']].map(([t, v]) => [t, async () => {
        const k = await pedir('Nombre de la propiedad');
        if (k) { o.props[k] = v; redibujar('Añadir propiedad')(); }
      }])))], { ico: 'script' }));

    partes.push(el('button', { class: 'boton-ancho', onclick: e => { const r = e.target.getBoundingClientRect(); menu(r.left, r.bottom, menuComponentes()); } }, 'Añadir componente'));
    return partes;
  }

  // Ajustes globales de la escena
  function ajuste(nombre) {
    const A = motor.ajustes;
    // Asegura subobjetos nuevos en proyectos antiguos
    A.audio ??= { maestro: 1, musica: 0.8, efectos: 1, silencio: false };
    A.depuracion ??= { mostrarFps: false, mostrarFisicas: false, mostrarLuces: false, mostrarEjes: true, pausaAlPerderFoco: false };
    A.mundo.pasosMax ??= 5; A.mundo.friccionAire ??= 0.02;
    A.vista.near ??= 0.1; A.vista.far ??= 1000; A.vista.nieblaColor ??= A.vista.fondo;
    A.graficos.colorAmbiente ??= '#9ec7ff'; A.graficos.rejillaColor ??= '#6a7a8a'; A.graficos.rejillaOpacidad ??= 0.45;
    A.jugador.sensibilidad ??= 0.005; A.jugador.invertirY ??= false; A.jugador.zoomMin ??= 2; A.jugador.zoomMax ??= 30; A.jugador.fovPrimera ??= 80; A.jugador.bob ??= 1;

    const f = (grupo, t, tipo, k, op) => campo(t, tipo, () => grupo ? A[grupo][k] : A[k],
      v => { (grupo ? A[grupo] : A)[k] = v; motor.aplicarAjustes(); if (grupo === 'efectos' && k === 'hora') motor.horaDelDia(v, true); }, cambiado(t), op);
    const num = (g, t, k, min, max, paso = 0.1) => f(g, t, 'numero', k, { min, max, paso });
    const ran = (g, t, k, min, max, paso = 0.05) => f(g, t, 'rango', k, { min, max, paso });
    const col = (g, t, k) => f(g, t, 'color', k);
    const si = (g, t, k) => f(g, t, 'booleano', k);
    const imagenes = ['', ...Object.keys(motor.archivos).filter(esImagen)];
    const s = (t, filas, ico) => componente(t, filas, { ico });
    const paneles = {
      Jugador: () => [
        s('Movimiento', [num('jugador', 'Andar', 'andar', 0.5, 30, 0.5), num('jugador', 'Correr', 'correr', 0.5, 60, 0.5), num('jugador', 'Vida máxima', 'vida', 1, 1000, 5),
          si('jugador', 'Puede disparar (Q)', 'disparo'), si('jugador', 'Puede empujar (G)', 'empuje')], 'persona'),
        s('Controles y sensación', [ran('jugador', 'Sensibilidad ratón', 'sensibilidad', 0.001, 0.02, 0.001), si('jugador', 'Invertir eje Y', 'invertirY'),
          ran('jugador', 'Balanceo de cámara', 'bob', 0, 2, 0.05), ran('jugador', 'FOV en 1ª persona', 'fovPrimera', 50, 120, 1)], 'mover'),
        s('Límites de cámara', [num('jugador', 'Zoom mínimo', 'zoomMin', 1, 20, 0.5), num('jugador', 'Zoom máximo', 'zoomMax', 5, 80, 0.5)], 'camara'),
        s('Punto de inicio', [num('jugador', 'X', 'inicioX'), num('jugador', 'Y', 'inicioY', 0), num('jugador', 'Z', 'inicioZ'),
          boton('Usar la posición de la vista', () => { const c = ed.escena3d.centro(); Object.assign(A.jugador, { inicioX: +c.x.toFixed(2), inicioZ: +c.z.toFixed(2) }); motor.aplicarAjustes(); redibujar('Punto de inicio')(); })], 'mover'),
        s('Aspecto', [si('jugador', 'Visible', 'visible'), ran('jugador', 'Tamaño', 'escala', 0.5, 3, 0.1), col('jugador', 'Camisa', 'camisa'), col('jugador', 'Pantalón', 'pantalon'), col('jugador', 'Piel', 'piel')], 'material'),
        s('Habilidades', [si('jugador', 'Disparo activo', 'disparo'), si('jugador', 'Empuje activo', 'empuje'), num('jugador', 'Distancia de cámara', 'distancia', 2, 40, 0.5)], 'jugar')],

      'Cámara': () => [
        s('Cámara de juego', [si('jugador', 'Primera persona', 'primera'), num('jugador', 'Distancia', 'distancia', 2, 40, 0.5), num('jugador', 'Altura', 'altura', 0, 10),
          num('jugador', 'Desplazamiento lateral', 'hombro', -5, 5), ran(null, 'Campo de visión', 'fov', 30, 120, 1)], 'camara'),
        s('Recorte (clipping)', [num('vista', 'Plano cercano (near)', 'near', 0.01, 10, 0.01), num('vista', 'Plano lejano (far)', 'far', 50, 5000, 10)], 'escena'),
        s('Composición', [ran('jugador', 'Balanceo caminando', 'bob', 0, 2, 0.05), ran('jugador', 'FOV 1ª persona', 'fovPrimera', 50, 120, 1), si('jugador', 'Invertir Y', 'invertirY')], 'mover')],

      Mundo: () => [
        s('Cuerpo del jugador', [num('mundo', 'Radio', 'radio', 0.1, 2, 0.05), num('mundo', 'Altura', 'altoCuerpo', 0.5, 5, 0.1), num('mundo', 'Escalón máximo', 'escalon', 0, 1.5, 0.05)], 'persona'),
        s('Físicas globales', [num('mundo', 'Gravedad', 'gravedad', -60, -1, 0.5), num('mundo', 'Salto', 'salto', 0, 40, 0.5), ran('mundo', 'Escala de tiempo', 'escalaTiempo', 0.1, 2, 0.05),
          num('mundo', 'Altura de caída', 'caidaLimite', -1000, 0, 1), num('mundo', 'Pasos máx. por frame', 'pasosMax', 1, 20, 1)], 'cubo'),
        s('Entorno', [col('vista', 'Color de fondo', 'fondo'), col('vista', 'Color de niebla', 'nieblaColor')], 'escena'),
        s('Suelo y rejilla', [num('graficos', 'Tamaño de suelo/rejilla', 'tamanoSuelo', 10, 400, 5), si('graficos', 'Rejilla visible', 'rejilla'),
          col('graficos', 'Color de rejilla', 'rejillaColor'), ran('graficos', 'Opacidad de rejilla', 'rejillaOpacidad', 0, 1, 0.05),
          si('reflejos', 'Suelo espejo', 'espejo')], 'rejilla')],

      'Iluminación': () => [
        s('Sol principal', [ran(null, 'Intensidad del sol', 'sol', 0, 8, 0.1), col('graficos', 'Color del sol', 'colorSol'),
          ran('graficos', 'Suavidad de sombras', 'sombraSuave', 0, 10, 0.5), si('vista', 'Sombras activas', 'sombras')], 'sol'),
        s('Sombras avanzadas', [f('graficos', 'Resolución mapa de sombras', 'lista', 'sombraTam', { opciones: [512, 1024, 2048, 4096] }),
          f('graficos', 'Tipo de sombra', 'lista', 'sombraTipo', { opciones: ['suave', 'pcf', 'dura'] })], 'cubo'),
        s('Ambiente y entorno', [ran('graficos', 'Luz ambiente', 'ambiente', 0, 3, 0.1), col('graficos', 'Color ambiente', 'colorAmbiente'),
          ran('reflejos', 'Reflejo de entorno (IBL)', 'entorno', 0, 3, 0.05)], 'material'),
        s('Cielo y atmósfera', [f('graficos', 'Imagen de cielo', 'lista', 'cieloImg', { opciones: imagenes }),
          si('graficos', 'Cielo procedural (atmosférico)', 'cieloProcedural'),
          ran('graficos', 'Turbidez', 'turbidez', 0, 20, 0.1), ran('graficos', 'Rayleigh', 'rayleigh', 0, 4, 0.1), ran('graficos', 'Mie', 'mie', 0, 0.1, 0.001), ran('graficos', 'Dirección Mie', 'mieDir', 0, 1, 0.01)], 'escena'),
        s('Niebla', [ran('vista', 'Niebla exponencial', 'niebla', 0, 0.1, 0.002), col('vista', 'Color de niebla', 'nieblaColor'),
          si('vista', 'Usar niebla lineal', 'nieblaLineal'), num('vista', 'Niebla cerca', 'nieblaCerca', 0, 500, 1), num('vista', 'Niebla lejos', 'nieblaLejos', 1, 2000, 1)], 'escena'),
        s('Tiempo y ciclo', [ran('efectos', 'Hora del día', 'hora', 0, 24, 0.25), si('efectos', 'Ciclo de día automático', 'cicloDia'), ran('efectos', 'Horas por segundo', 'velocidadDia', 0, 4, 0.1)], 'paso')],

      'Cielo': () => [
        s('Fondo', [col('vista', 'Color de fondo', 'fondo'), f('graficos', 'Imagen HDR/skybox', 'lista', 'cieloImg', { opciones: imagenes })], 'escena'),
        s('Cielo procedural', [si('graficos', 'Activar cielo procedural', 'cieloProcedural'), ran('graficos', 'Turbidez', 'turbidez', 0, 20, 0.1), ran('graficos', 'Rayleigh', 'rayleigh', 0, 4, 0.1), ran('graficos', 'Mie', 'mie', 0, 0.1, 0.001), ran('graficos', 'Dirección Mie', 'mieDir', 0, 1, 0.01)], 'sol'),
        s('Hora solar', [ran('efectos', 'Hora del día', 'hora', 0, 24, 0.25), si('efectos', 'Ciclo automático', 'cicloDia'), ran('efectos', 'Velocidad (horas/s)', 'velocidadDia', 0, 4, 0.1)], 'paso')],

      'Niebla': () => [
        s('Niebla exponencial', [ran('vista', 'Densidad', 'niebla', 0, 0.1, 0.002), col('vista', 'Color', 'nieblaColor')], 'escena'),
        s('Niebla lineal', [si('vista', 'Activar modo lineal', 'nieblaLineal'), num('vista', 'Inicio (cerca)', 'nieblaCerca', 0, 500, 1), num('vista', 'Fin (lejos)', 'nieblaLejos', 1, 2000, 1)], 'escena'),
        s('Consejo', [el('div', { class: 'aviso' }, 'Usa niebla lineal para niveles cerrados y exponencial para exteriores. El color suele combinar con el fondo/cielo.')], 'material')],

      'Gráficos': () => [
        s('Presets de calidad', [
          boton('Bajo (rendimiento)', () => { Object.assign(A.vista,{resolucion:0.75,sombras:true}); Object.assign(A.graficos,{dprMax:1,sombraTam:1024,sombraTipo:'dura',anisotropia:2}); Object.assign(A.efectos,{bloom:false,ssao:false,dof:false,fxaa:false,vineta:false,grano:0,aberracion:0}); motor.aplicarAjustes(); redibujar('Preset gráfico')(); }),
          boton('Medio', () => { Object.assign(A.vista,{resolucion:1,sombras:true}); Object.assign(A.graficos,{dprMax:1.5,sombraTam:2048,sombraTipo:'pcf',anisotropia:4}); Object.assign(A.efectos,{bloom:true,fuerza:0.4,ssao:false,dof:false,fxaa:true,vineta:true,grano:0,aberracion:0}); motor.aplicarAjustes(); redibujar('Preset gráfico')(); }),
          boton('Alto', () => { Object.assign(A.vista,{resolucion:1,sombras:true}); Object.assign(A.graficos,{dprMax:2,sombraTam:2048,sombraTipo:'suave',anisotropia:8}); Object.assign(A.efectos,{bloom:true,fuerza:0.6,ssao:true,dof:false,fxaa:true,vineta:true,grano:0,aberracion:0}); motor.aplicarAjustes(); redibujar('Preset gráfico')(); }),
          boton('Ultra (cinemático)', () => { Object.assign(A.vista,{resolucion:1,sombras:true}); Object.assign(A.graficos,{dprMax:2,sombraTam:4096,sombraTipo:'suave',anisotropia:16}); Object.assign(A.efectos,{bloom:true,fuerza:0.7,ssao:true,dof:true,fxaa:true,vineta:true,grano:8,aberracion:2}); motor.aplicarAjustes(); redibujar('Preset gráfico')(); })
        ], 'luz'),
        s('Imagen y tono', [f('graficos', 'Mapa de tonos', 'lista', 'tono', { opciones: Object.keys(tonos) }), ran('vista', 'Exposición', 'exposicion', 0.2, 3),
          ran('vista', 'Resolución interna', 'resolucion', 0.5, 2, 0.25), f('graficos', 'Límite de píxeles (DPR)', 'lista', 'dprMax', { opciones: [1, 1.5, 2, 3] })], 'camara'),
        s('Calidad de texturas', [f('graficos', 'Anisotropía', 'lista', 'anisotropia', { opciones: [1, 2, 4, 8, 16] })], 'material'),
        s('Suelo / materiales de escena', [col('graficos', 'Color de suelo', 'suelo'), f('graficos', 'Imagen de suelo', 'lista', 'sueloImg', { opciones: imagenes }), si('graficos', 'Mostrar suelo base', 'verSuelo')], 'cubo')],

      'Físicas': () => [
        s('Mundo', [num('mundo', 'Gravedad', 'gravedad', -60, -1, 0.5), num('mundo', 'Salto', 'salto', 0, 40, 0.5), ran('mundo', 'Escala de tiempo', 'escalaTiempo', 0.1, 2, 0.05)], 'cubo'),
        s('Jugador (colisión)', [num('mundo', 'Radio cápsula', 'radio', 0.1, 2, 0.05), num('mundo', 'Altura cápsula', 'altoCuerpo', 0.5, 5, 0.1), num('mundo', 'Escalón máximo', 'escalon', 0, 1.5, 0.05)], 'persona'),
        s('Simulación', [num('mundo', 'Altura de caída (respawn)', 'caidaLimite', -1000, 0, 1), num('mundo', 'Pasos máx. por frame', 'pasosMax', 1, 20, 1)], 'paso')],

      'Render': () => [
        s('Bloom / Resplandor', [si('efectos', 'Activado', 'bloom'), ran('efectos', 'Fuerza', 'fuerza', 0, 3), ran('graficos', 'Umbral', 'umbral', 0, 1), ran('graficos', 'Radio', 'radio', 0, 1)], 'luz'),
        s('Oclusión ambiental (SSAO)', [si('efectos', 'Activado', 'ssao'), ran('efectos', 'Radio', 'ssaoRadio', 0.5, 16, 0.5), ran('efectos', 'Intensidad', 'ssaoIntensidad', 0, 4, 0.1)], 'cubo'),
        s('Profundidad de campo (DOF)', [si('efectos', 'Activado', 'dof'), ran('efectos', 'Distancia de foco', 'dofFoco', 1, 200, 1), ran('efectos', 'Apertura', 'dofApertura', 0.00001, 0.001, 0.00001), ran('efectos', 'Desenfoque máx.', 'dofMax', 0, 0.05, 0.001)], 'camara'),
        s('Anti-aliasing y pantalla', [si('efectos', 'FXAA', 'fxaa'), si('efectos', 'Viñeta', 'vineta'), ran('efectos', 'Oscuridad viñeta', 'vinetaOscuridad', 0, 2, 0.05), ran('efectos', 'Offset viñeta', 'vinetaOffset', 0, 2, 0.05)], 'material'),
        s('Color grading', [ran('efectos', 'Brillo imagen', 'brilloImg', -0.5, 0.5, 0.01), ran('efectos', 'Contraste', 'contraste', 0.2, 2.5, 0.01), ran('efectos', 'Saturación', 'saturacion', 0, 2.5, 0.01),
          col('efectos', 'Tinte de color', 'tinte'), ran('efectos', 'Fuerza del tinte', 'tinteFuerza', 0, 1, 0.01)], 'material'),
        s('Efectos de película / estilo', [ran('efectos', 'Grano de película', 'grano', 0, 100, 1), ran('efectos', 'Aberración cromática', 'aberracion', 0, 100, 1),
          ran('efectos', 'Scanlines', 'scanlines', 0, 1, 0.01), ran('efectos', 'Posterización (niveles)', 'posterizar', 0, 32, 1)], 'luz')],

      'Audio': () => [
        s('Volumen maestro', [ran('audio', 'Volumen general', 'maestro', 0, 1, 0.01), si('audio', 'Silenciar todo', 'silencio')], 'audio'),
        s('Canales', [ran('audio', 'Música', 'musica', 0, 1, 0.01), ran('audio', 'Efectos', 'efectos', 0, 1, 0.01)], 'audio'),
        s('Prueba rápida', [boton('Probar sonido moneda', () => motor.sonar('moneda', 0.6)), boton('Probar sonido salto', () => motor.sonar('salto', 0.6)), boton('Probar sonido portal', () => motor.sonar('portal', 0.6))], 'jugar')],

      'Entrada': () => [
        s('Ratón', [ran('jugador', 'Sensibilidad', 'sensibilidad', 0.001, 0.02, 0.001), si('jugador', 'Invertir eje Y', 'invertirY')], 'mover'),
        s('Cámara / zoom', [num('jugador', 'Zoom mínimo', 'zoomMin', 1, 20, 0.5), num('jugador', 'Zoom máximo', 'zoomMax', 5, 80, 0.5), ran('jugador', 'FOV 1ª persona', 'fovPrimera', 50, 120, 1)], 'camara')],

      'Depuración': () => [
        s('Rendimiento', [si('depuracion', 'Mostrar estadísticas', 'mostrarFps')], 'paso'),
        s('Visualización', [si('depuracion', 'Mostrar colisiones/físicas', 'mostrarFisicas'), si('depuracion', 'Mostrar ayudas de luces', 'mostrarLuces'), si('depuracion', 'Mostrar ejes/orientación', 'mostrarEjes')], 'escena'),
        s('Comportamiento del editor', [si('depuracion', 'Pausar juego al perder foco', 'pausaAlPerderFoco')], 'cubo'),
        s('Acciones', [boton('Limpiar consola', () => { $('mensajes').innerHTML=''; }), boton('Volcar ajustes a consola', () => motor.registrar('info', JSON.stringify(motor.ajustes, null, 2)))], 'script')]
    };
    const lista = paneles[nombre];
    if (!lista) return [el('div', { class: 'aviso' }, 'Sin ajustes para esta categoría.')];
    return [el('div', { class: 'cabecera-objeto' }, el('strong', { style: 'grid-column:1/-1' }, 'Ajustes: ' + nombre)), ...lista()];
  }

  function archivo(ruta) {
    const t = motor.archivos[ruta];
    if (t === undefined) return [el('div', { class: 'aviso' }, 'El archivo ya no existe')];
    const partes = [el('div', { class: 'cabecera-objeto' }, el('strong', { style: 'grid-column:1/-1' }, ruta.split('/').pop())),
      el('div', { class: 'aviso' }, `${ruta}\n${(t.length / 1024).toFixed(1)} KB`)];
    if (esImagen(ruta)) partes.push(el('img', { class: 'previa', src: t }),
      el('div', { class: 'aviso' }, ...[['Aplicar a la selección', () => ed.proyecto.aplicarImagen(ruta, ed.ultimaSeleccion ?? [])],
        ['Usar en el suelo', () => ed.proyecto.aplicarImagen(ruta, motor.objetos.filter(o => o.etiqueta === 'plataforma'))],
        ['Usar de cielo', () => { motor.ajustes.graficos.cieloImg = ruta; motor.aplicarAjustes(); ed.anotar('Cielo'); }]].map(([n, f]) => boton(n, f))));
    else if (esAudio(ruta)) partes.push(el('audio', { class: 'previa', controls: true, src: t }));
    else if (esModelo(ruta)) partes.push(el('div', { class: 'aviso' },
      boton('Añadir como modelo', () => ed.proyecto.soltarEnEscena(ruta)), boton('Añadir como mapa', () => ed.proyecto.soltarEnEscena(ruta, null, true))));
    else partes.push(el('pre', { class: 'previa-texto' }, t.slice(0, 4000)),
      el('div', { class: 'aviso' }, boton('Editar', () => ed.proyecto.editar(ruta))));
    return partes;
  }

  function pintar() {
    if (ed.sel.length) ed.ultimaSeleccion = [...ed.sel];
    const caja = $('inspector'), arriba = caja.scrollTop;
    const lista = objetivos();
    let partes;
    if (motor.jugando && !lista.length) partes = [el('div', { class: 'aviso' }, 'Jugando. Los cambios se descartan al parar.')];
    else if (lista.length) partes = objeto(lista);
    else if (ed.ajuste) partes = ajuste(ed.ajuste);
    else if (ed.archivo) partes = archivo(ed.archivo);
    else partes = [el('div', { class: 'aviso' }, 'Selecciona un objeto, un archivo o un ajuste en la jerarquía.')];
    caja.replaceChildren(...partes);
    ed.alPintarInspector?.();
    caja.scrollTop = arriba;
  }

  // Actualiza posición, rotación y escala mientras se arrastra el gizmo
  function sincronizar() {
    const o = objetivos().at(-1);
    if (!o) return;
    const valores = { 'Posición': [o.x, o.y, o.z], 'Rotación': o.rot.map(v => v * 180 / Math.PI), 'Escala': [o.ancho, o.alto, o.fondo] };
    for (const [n, v] of Object.entries(valores)) {
      for (const i of $('inspector').querySelectorAll(`[data-vector="${n}"] input`)) {
        if (i !== document.activeElement) i.value = Math.round(v[i.dataset.eje] * 1000) / 1000;
      }
    }
  }

  return { pintar, sincronizar, menuComponentes };
}
