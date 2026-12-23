// Panel Inspector: propiedades del objeto, de varios objetos, de un archivo o de la escena.
import { formas, comportamientos, texturas, componentesNuevos, porDefecto, tonos, esImagen, esModelo, esAudio } from '../runtime.js';
import { $, el, boton, menu, pedir, campo, vector, componente, dialogo, icono } from './ui.js';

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


  // Ajustes globales de la escena (subconfiguraciones en ventana + Aplicar)
  function ajuste(nombre) {
    const A = motor.ajustes;
    // Compat con proyectos antiguos
    A.audio ??= { maestro: 1, musica: 0.8, efectos: 1, silencio: false };
    A.depuracion ??= { mostrarFps: false, mostrarFisicas: false, mostrarLuces: false, mostrarEjes: true, pausaAlPerderFoco: false };
    A.rendimiento ??= { modoCalidad: 'Alto', limitarFps: false, fpsObjetivo: 60, pausaSegundoPlano: true, preCargarModelos: true, sombrasDinamicas: true, distanciaDibujado: 500 };
    A.interfaz ??= { escalaUi: 100, densidad: 'comoda', animacionesUi: true, mostrarConsejos: true, confirmarBorrado: true, idioma: 'es' };
    A.jugabilidad ??= { dificultad: 'Normal', vidas: 3, reintentos: true, autoguardado: true, tiempoLimite: 0, mostrarHud: true, mostrarPuntero: true };
    A.mundo.pasosMax ??= 5; A.mundo.friccionAire ??= 0.02; A.mundo.vientoX ??= 0; A.mundo.vientoZ ??= 0; A.mundo.subPasos ??= 1;
    A.vista.near ??= 0.1; A.vista.far ??= 1000; A.vista.nieblaColor ??= A.vista.fondo; A.vista.vignette ??= false;
    A.graficos.colorAmbiente ??= '#9ec7ff'; A.graficos.rejillaColor ??= '#6a7a8a'; A.graficos.rejillaOpacidad ??= 0.45;
    A.graficos.brillo ??= 0; A.graficos.contraste ??= 0; A.graficos.saturacion ??= 0;
    A.jugador.sensibilidad ??= 0.005; A.jugador.invertirY ??= false; A.jugador.zoomMin ??= 2; A.jugador.zoomMax ??= 30; A.jugador.fovPrimera ??= 80; A.jugador.bob ??= 1;
    A.jugador.inercia ??= 0.1; A.jugador.alturaOjos ??= 1.75; A.jugador.velocidadAgachado ??= 1.8;

    const imagenes = ['', ...Object.keys(motor.archivos).filter(esImagen)];
    const clonar = v => JSON.parse(JSON.stringify(v));

    function abrirVentana(titulo, construir) {
      const borrador = clonar(ajustesPorDefecto(), A);
      const defs = ajustesPorDefecto();
      for (const k of Object.keys(defs)) if (typeof defs[k] === 'object' && defs[k] && !Array.isArray(defs[k])) borrador[k] = { ...defs[k], ...(borrador[k]||{}) };
      window.__gladosBorrador = borrador;
      window.__resetKeys = [];

      const aplicar = () => {
        for (const k of Object.keys(borrador)) {
          if (typeof borrador[k] === 'object' && borrador[k] !== null && !Array.isArray(borrador[k])) A[k] = { ...(A[k]||{}), ...borrador[k] };
          else A[k] = borrador[k];
        }
        motor.aplicarAjustes?.();
        ed.escena3d?.marcar();
        ed.refrescar();
        ed.avisar(`Cambios aplicados: ${titulo}`);
        delete window.__gladosBorrador;
      };
      const resetear = () => {
        const dfl = ajustesPorDefecto();
        (window.__resetKeys||[]).forEach(([sec,key]) => { if(sec && borrador[sec]) borrador[sec][key]=dfl[sec]?.[key]; else borrador[key]=dfl[key]; });
        d.close();
        delete window.__gladosBorrador;
        abrirVentana(titulo, construir);
        ed.avisar('Subconfiguración restablecida al valor por defecto (borrador). Pulsa Aplicar cambios para confirmar.');
      };

      const bloques = construir(helpers(borrador, null, false));
      const cuerpo = el('div', { class:'ajustes-ventana' }, el('div',{class:'cuerpo-grid'}, ...bloques));
      const d = dialogo(titulo, cuerpo, [
        ['Cancelar', () => { delete window.__gladosBorrador; }],
        ['Restablecer', () => { resetear(); }],
        ['Aplicar cambios', () => { aplicar(); }]
      ]);
      d.addEventListener('close', () => { if (window.__gladosBorrador === borrador) delete window.__gladosBorrador; }, { once:true });
    }

    function borradorQuick(){ return window.__gladosBorrador || A; }

    const lista = paneles[nombre];
    if (!lista) return [el('div', { class: 'aviso' }, 'Sin ajustes para esta categoría.')];
    return [el('div', { class: 'cabecera-objeto' }, el('strong', { style: 'grid-column:1/-1' }, 'Ajustes: ' + nombre)),
      el('div', { class: 'aviso' }, 'Cada apartado se edita en una ventana aparte. Pulsa "Aplicar cambios" dentro de la ventana para confirmar.'),
      ...lista()];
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
