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
      const borrador = clonar(A);
      window.__gladosBorrador = borrador;
      const def = (motor.ajustesPorDefecto?.() ?? {});
      // asegurar ramas en borrador
      for (const k of ['audio','depuracion','rendimiento','interfaz','jugabilidad','mundo','vista','reflejos','efectos','jugador','graficos']) {
        borrador[k] ??= clonar(def[k] ?? (A[k] && typeof A[k]==='object' ? A[k] : {}));
      }
      const mk = (src) => {
        const f = (grupo, t, tipo, k, op) => campo(t, tipo, () => grupo ? src[grupo]?.[k] : src[k],
          v => { if (grupo) { src[grupo] ??= {}; src[grupo][k] = v; } else src[k] = v; }, () => {}, op);
        return {
          num:(g,t,k,min,max,paso=0.1)=>f(g,t,'numero',k,{min,max,paso}),
          ran:(g,t,k,min,max,paso=0.05)=>f(g,t,'rango',k,{min,max,paso}),
          col:(g,t,k)=>f(g,t,'color',k),
          si:(g,t,k)=>f(g,t,'booleano',k),
          lis:(g,t,k,opciones)=>f(g,t,'lista',k,{opciones})
        };
      };
      const ui = mk(borrador);
      const grupos = construir(ui, borrador, imagenes, def);
      const cuerpo = el('div', { class: 'inspector ajustes-ventana' },
        el('div', { class: 'aviso' }, 'Cambios en borrador: no se aplican hasta pulsar "Aplicar cambios".'),
        ...grupos.map(g => componente(g.titulo, g.filas, { ico: g.ico })));
      const aplicar = () => {
        delete window.__gladosBorrador;
        for (const k of Object.keys(borrador)) {
          if (borrador[k] && typeof borrador[k] === 'object' && !Array.isArray(borrador[k])) { A[k] ??= {}; Object.assign(A[k], borrador[k]); }
          else A[k] = borrador[k];
        }
        motor.aplicarAjustes?.();
        if (borrador.efectos?.hora !== undefined) motor.horaDelDia?.(borrador.efectos.hora, true);
        ed.anotar(titulo); ed.refrescar(); ed.avisar('Aplicado: ' + titulo);
      };
      const resetear = () => {
        const d = motor.ajustesPorDefecto?.() ?? {};
        for (const g of grupos) for (const [grp,k] of (g.resetKeys||[])) {
          if (grp) { borrador[grp] ??= {}; borrador[grp][k] = d?.[grp]?.[k] ?? A?.[grp]?.[k]; }
          else borrador[k] = d?.[k] ?? A?.[k];
        }
        dialogo(titulo, el('div',{class:'aviso'},'Subconfiguración restablecida. Reabre la ventana para ver valores por defecto.'), [['Cerrar']]);
      };
      const d = dialogo(titulo, cuerpo, [['Cancelar', () => { delete window.__gladosBorrador; }], ['Restablecer', () => { resetear(); return false; }], ['Aplicar cambios', () => { aplicar(); }]]);
      d?.addEventListener?.('close', () => { if (window.__gladosBorrador === borrador) delete window.__gladosBorrador; });
    }

    const tarjeta = (titulo, desc, ico, abrir) => el('div', { class: 'componente tarjeta-ajuste' },
      el('div', { class: 'titulo', onclick: abrir }, icono(ico || 'cubo'), el('span', {}, titulo), el('span', { class: 'hueco' }), boton('Configurar', e => { e.stopPropagation(); abrir(); }, { ico: 'mover' })),
      el('div', { class: 'cuerpo' }, el('div', { class: 'aviso' }, desc), boton('Abrir subconfiguración', abrir)));

    const paneles = {
      Jugador: () => [
        tarjeta('Movimiento', 'Velocidad, vida y capacidades básicas.', 'persona', () => abrirVentana('Jugador · Movimiento', ({num,si,ran}) => [
          { titulo:'Velocidades', ico:'persona', resetKeys:[['jugador','andar'],['jugador','correr'],['jugador','velocidadAgachado']], filas:[num('jugador','Andar','andar',0.5,30,0.5), num('jugador','Correr','correr',0.5,60,0.5), num('jugador','Velocidad agachado','velocidadAgachado',0.2,20,0.1)] },
          { titulo:'Resistencia', ico:'cubo', resetKeys:[['jugador','vida']], filas:[num('jugador','Vida máxima','vida',1,1000,5), ran('jugador','Inercia de movimiento','inercia',0,1,0.01)] },
          { titulo:'Acciones', ico:'jugar', resetKeys:[['jugador','disparo'],['jugador','empuje']], filas:[si('jugador','Puede disparar (Q)','disparo'), si('jugador','Puede empujar (G)','empuje')] },
        ])),
        tarjeta('Controles y cámara', 'Sensibilidad, inversión, FOV y límites de zoom.', 'camara', () => abrirVentana('Jugador · Controles y cámara', ({num,ran,si}) => [
          { titulo:'Ratón', ico:'mover', resetKeys:[['jugador','sensibilidad'],['jugador','invertirY']], filas:[ran('jugador','Sensibilidad ratón','sensibilidad',0.001,0.02,0.001), si('jugador','Invertir eje Y','invertirY')] },
          { titulo:'Cámara', ico:'camara', resetKeys:[['jugador','bob'],['jugador','fovPrimera'],['jugador','alturaOjos']], filas:[ran('jugador','Balanceo de cámara','bob',0,2,0.05), ran('jugador','FOV 1ª persona','fovPrimera',50,120,1), num('jugador','Altura de ojos','alturaOjos',0.5,3,0.05)] },
          { titulo:'Zoom', ico:'camara', resetKeys:[['jugador','zoomMin'],['jugador','zoomMax'],['jugador','distancia']], filas:[num('jugador','Zoom mínimo','zoomMin',1,20,0.5), num('jugador','Zoom máximo','zoomMax',5,80,0.5), num('jugador','Distancia inicial','distancia',2,40,0.5)] },
        ])),
        tarjeta('Punto de inicio', 'Coordenadas de aparición y colocación rápida.', 'mover', () => abrirVentana('Jugador · Punto de inicio', ({num}) => [
          { titulo:'Coordenadas', ico:'mover', resetKeys:[['jugador','inicioX'],['jugador','inicioY'],['jugador','inicioZ']], filas:[num('jugador','X','inicioX',-9999,9999,0.5), num('jugador','Y','inicioY',-9999,9999,0.5), num('jugador','Z','inicioZ',-9999,9999,0.5),
            boton('Usar posición de la vista', () => { const c = ed.escena3d.centro(); const b=window.__gladosBorrador; if(b){ b.jugador.inicioX=+c.x.toFixed(2); b.jugador.inicioZ=+c.z.toFixed(2); ed.avisar('Posición copiada al borrador (pulsa Aplicar).'); } })] },
        ])),
        tarjeta('Apariencia', 'Visibilidad, escala y colores del personaje.', 'material', () => abrirVentana('Jugador · Apariencia', ({si,ran,col}) => [
          { titulo:'Visibilidad y tamaño', ico:'persona', resetKeys:[['jugador','visible'],['jugador','escala']], filas:[si('jugador','Visible','visible'), ran('jugador','Tamaño','escala',0.5,3,0.1)] },
          { titulo:'Colores', ico:'material', resetKeys:[['jugador','camisa'],['jugador','pantalon'],['jugador','piel']], filas:[col('jugador','Camisa','camisa'), col('jugador','Pantalón','pantalon'), col('jugador','Piel','piel')] },
        ])),
      ],

      'Cámara': () => [
        tarjeta('Modo de cámara', 'Primera/tercera persona y encuadre.', 'camara', () => abrirVentana('Cámara · Modo', ({si,num,ran}) => [
          { titulo:'Encuadre', ico:'camara', resetKeys:[['jugador','primera'],['jugador','distancia'],['jugador','altura'],['jugador','hombro'],[null,'fov']], filas:[si('jugador','Primera persona','primera'), num('jugador','Distancia','distancia',2,40,0.5), num('jugador','Altura','altura',0,10,0.1), num('jugador','Desplazamiento lateral','hombro',-5,5,0.1), ran(null,'Campo de visión','fov',30,120,1)] },
          { titulo:'Primera persona', ico:'camara', resetKeys:[['jugador','fovPrimera'],['jugador','alturaOjos']], filas:[ran('jugador','FOV 1ª persona','fovPrimera',50,120,1), num('jugador','Altura de ojos','alturaOjos',0.5,3,0.05)] },
        ])),
        tarjeta('Recorte y distancia', 'Planos near/far y rango de dibujado.', 'escena', () => abrirVentana('Cámara · Recorte', ({num}) => [
          { titulo:'Clipping', ico:'escena', resetKeys:[['vista','near'],['vista','far']], filas:[num('vista','Plano cercano (near)','near',0.01,10,0.01), num('vista','Plano lejano (far)','far',50,5000,10)] },
          { titulo:'Rendimiento visual', ico:'cubo', resetKeys:[['rendimiento','distanciaDibujado']], filas:[num('rendimiento','Distancia de dibujado','distanciaDibujado',50,5000,10)] },
        ])),
      ],

      'Mundo': () => [
        tarjeta('Físicas globales', 'Gravedad, salto y escala temporal.', 'cubo', () => abrirVentana('Mundo · Físicas', ({num,ran}) => [
          { titulo:'Física', ico:'cubo', resetKeys:[['mundo','gravedad'],['mundo','salto'],['mundo','escalaTiempo']], filas:[num('mundo','Gravedad','gravedad',-60,-1,0.5), num('mundo','Salto','salto',0,40,0.5), ran('mundo','Escala de tiempo','escalaTiempo',0.1,2,0.05)] },
          { titulo:'Simulación', ico:'paso', resetKeys:[['mundo','caidaLimite'],['mundo','pasosMax'],['mundo','subPasos']], filas:[num('mundo','Altura de caída (respawn)','caidaLimite',-1000,0,1), num('mundo','Pasos máx. por frame','pasosMax',1,20,1), num('mundo','Subpasos físicos','subPasos',1,8,1)] },
        ])),
        tarjeta('Entorno y suelo', 'Fondo, niebla base, rejilla y suelo.', 'escena', () => abrirVentana('Mundo · Entorno', ({num,si,ran,col,lis}) => [
          { titulo:'Entorno', ico:'escena', resetKeys:[['vista','fondo'],['vista','nieblaColor']], filas:[col('vista','Color de fondo','fondo'), col('vista','Color de niebla','nieblaColor')] },
          { titulo:'Suelo y rejilla', ico:'rejilla', resetKeys:[['graficos','tamanoSuelo'],['graficos','rejilla'],['graficos','rejillaColor'],['graficos','rejillaOpacidad'],['reflejos','espejo']], filas:[num('graficos','Tamaño de suelo/rejilla','tamanoSuelo',10,400,5), si('graficos','Rejilla visible','rejilla'), col('graficos','Color de rejilla','rejillaColor'), ran('graficos','Opacidad de rejilla','rejillaOpacidad',0,1,0.05), si('reflejos','Suelo espejo','espejo')] },
        ])),
        tarjeta('Viento y ambiente', 'Fuerzas ambientales extra (visual/gameplay ligero).', 'sol', () => abrirVentana('Mundo · Viento', ({num,ran}) => [
          { titulo:'Viento', ico:'sol', resetKeys:[['mundo','vientoX'],['mundo','vientoZ'],['mundo','friccionAire']], filas:[num('mundo','Viento X','vientoX',-20,20,0.1), num('mundo','Viento Z','vientoZ',-20,20,0.1), ran('mundo','Fricción del aire','friccionAire',0,1,0.01)] },
        ])),
      ],

      'Físicas': () => [
        tarjeta('Cuerpo del jugador', 'Cápsula de colisión y pasos.', 'persona', () => abrirVentana('Físicas · Cuerpo', ({num}) => [
          { titulo:'Cápsula', ico:'persona', resetKeys:[['mundo','radio'],['mundo','altoCuerpo'],['mundo','escalon']], filas:[num('mundo','Radio cápsula','radio',0.1,2,0.05), num('mundo','Altura cápsula','altoCuerpo',0.5,5,0.1), num('mundo','Escalón máximo','escalon',0,1.5,0.05)] },
        ])),
        tarjeta('Motor de simulación', 'Estabilidad y respuesta de físicas.', 'cubo', () => abrirVentana('Físicas · Simulación', ({num,ran}) => [
          { titulo:'Simulación', ico:'cubo', resetKeys:[['mundo','gravedad'],['mundo','escalaTiempo'],['mundo','pasosMax'],['mundo','subPasos']], filas:[num('mundo','Gravedad','gravedad',-60,-1,0.5), ran('mundo','Escala de tiempo','escalaTiempo',0.1,2,0.05), num('mundo','Pasos máx. por frame','pasosMax',1,20,1), num('mundo','Subpasos','subPasos',1,8,1)] },
        ])),
      ],

      'Iluminación': () => [
        tarjeta('Sol y sombras', 'Luz principal, intensidad y calidad de sombras.', 'sol', () => abrirVentana('Iluminación · Sol y sombras', ({num,ran,col,si,lis}) => [
          { titulo:'Sol principal', ico:'sol', resetKeys:[[null,'sol'],['graficos','colorSol'],['graficos','sombraSuave'],['vista','sombras']], filas:[ran(null,'Intensidad del sol','sol',0,8,0.1), col('graficos','Color del sol','colorSol'), ran('graficos','Suavidad de sombras','sombraSuave',0,10,0.5), si('vista','Sombras activas','sombras')] },
          { titulo:'Sombras avanzadas', ico:'cubo', resetKeys:[['graficos','sombraTam'],['graficos','sombraTipo']], filas:[lis('graficos','Resolución mapa de sombras','sombraTam',[512,1024,2048,4096]), lis('graficos','Tipo de sombra','sombraTipo',['suave','pcf','dura'])] },
        ])),
        tarjeta('Ambiente / IBL', 'Luz ambiente y reflejos del entorno.', 'material', () => abrirVentana('Iluminación · Ambiente', ({ran,col}) => [
          { titulo:'Ambiente', ico:'material', resetKeys:[['graficos','ambiente'],['graficos','colorAmbiente'],['reflejos','entorno']], filas:[ran('graficos','Luz ambiente','ambiente',0,3,0.1), col('graficos','Color ambiente','colorAmbiente'), ran('reflejos','Reflejo de entorno (IBL)','entorno',0,3,0.05)] },
        ])),
      ],

      'Cielo': () => [
        tarjeta('Fondo y skybox', 'Color de fondo o imagen de cielo.', 'escena', () => abrirVentana('Cielo · Fondo', ({col,lis}) => [
          { titulo:'Fondo', ico:'escena', resetKeys:[['vista','fondo'],['graficos','cieloImg']], filas:[col('vista','Color de fondo','fondo'), lis('graficos','Imagen HDR/skybox','cieloImg',imagenes)] },
        ])),
        tarjeta('Cielo procedural', 'Atmósfera física y hora solar.', 'sol', () => abrirVentana('Cielo · Procedural', ({si,ran}) => [
          { titulo:'Atmósfera', ico:'sol', resetKeys:[['graficos','cieloProcedural'],['graficos','turbidez'],['graficos','rayleigh'],['graficos','mie'],['graficos','mieDir']], filas:[si('graficos','Activar cielo procedural','cieloProcedural'), ran('graficos','Turbidez','turbidez',0,20,0.1), ran('graficos','Rayleigh','rayleigh',0,4,0.1), ran('graficos','Mie','mie',0,0.1,0.001), ran('graficos','Dirección Mie','mieDir',0,1,0.01)] },
          { titulo:'Hora solar', ico:'paso', resetKeys:[['efectos','hora'],['efectos','cicloDia'],['efectos','velocidadDia']], filas:[ran('efectos','Hora del día','hora',0,24,0.25), si('efectos','Ciclo automático','cicloDia'), ran('efectos','Velocidad (horas/s)','velocidadDia',0,4,0.1)] },
        ])),
      ],

      'Niebla': () => [
        tarjeta('Niebla exponencial', 'Densidad y color para exteriores.', 'escena', () => abrirVentana('Niebla · Exponencial', ({ran,col}) => [
          { titulo:'Exponencial', ico:'escena', resetKeys:[['vista','niebla'],['vista','nieblaColor']], filas:[ran('vista','Densidad','niebla',0,0.1,0.002), col('vista','Color','nieblaColor')] },
        ])),
        tarjeta('Niebla lineal', 'Rango cercano/lejano para interiores.', 'escena', () => abrirVentana('Niebla · Lineal', ({si,num,col}) => [
          { titulo:'Lineal', ico:'escena', resetKeys:[['vista','nieblaLineal'],['vista','nieblaCerca'],['vista','nieblaLejos'],['vista','nieblaColor']], filas:[si('vista','Activar modo lineal','nieblaLineal'), num('vista','Inicio (cerca)','nieblaCerca',0,500,1), num('vista','Fin (lejos)','nieblaLejos',1,2000,1), col('vista','Color','nieblaColor')] },
        ])),
      ],

      'Gráficos': () => [
        tarjeta('Presets de calidad', 'Aplica perfiles rápidos (requiere Aplicar).', 'luz', () => abrirVentana('Gráficos · Presets', ({lis}) => [
          { titulo:'Perfil', ico:'luz', resetKeys:[['rendimiento','modoCalidad']], filas:[lis('rendimiento','Modo de calidad','modoCalidad',['Bajo','Medio','Alto','Ultra','Personalizado']),
            boton('Aplicar preset Bajo', () => { Object.assign(borradorQuick().vista,{resolucion:0.75,sombras:true}); Object.assign(borradorQuick().graficos,{dprMax:1,sombraTam:1024,sombraTipo:'dura',anisotropia:2}); Object.assign(borradorQuick().efectos,{bloom:false,ssao:false,dof:false,fxaa:false,vineta:false,grano:0,aberracion:0}); }),
            boton('Aplicar preset Medio', () => { const b=borradorQuick(); Object.assign(b.vista,{resolucion:1,sombras:true}); Object.assign(b.graficos,{dprMax:1.5,sombraTam:2048,sombraTipo:'pcf',anisotropia:4}); Object.assign(b.efectos,{bloom:true,fuerza:0.4,ssao:false,dof:false,fxaa:true,vineta:true,grano:0,aberracion:0}); }),
            boton('Aplicar preset Alto', () => { const b=borradorQuick(); Object.assign(b.vista,{resolucion:1,sombras:true}); Object.assign(b.graficos,{dprMax:2,sombraTam:2048,sombraTipo:'suave',anisotropia:8}); Object.assign(b.efectos,{bloom:true,fuerza:0.6,ssao:true,dof:false,fxaa:true,vineta:true,grano:0,aberracion:0}); }),
            boton('Aplicar preset Ultra', () => { const b=borradorQuick(); Object.assign(b.vista,{resolucion:1,sombras:true}); Object.assign(b.graficos,{dprMax:2,sombraTam:4096,sombraTipo:'suave',anisotropia:16}); Object.assign(b.efectos,{bloom:true,fuerza:0.7,ssao:true,dof:true,fxaa:true,vineta:true,grano:8,aberracion:2}); }),
            el('div',{class:'aviso'},'Los presets modifican el borrador. Pulsa "Aplicar cambios" para confirmarlos.')] }
        ])),
        tarjeta('Imagen y pantalla', 'Tono, exposición, resolución y DPR.', 'camara', () => abrirVentana('Gráficos · Imagen', ({lis,ran}) => [
          { titulo:'Imagen y tono', ico:'camara', resetKeys:[['graficos','tono'],['vista','exposicion'],['vista','resolucion'],['graficos','dprMax']], filas:[lis('graficos','Mapa de tonos','tono',Object.keys(tonos)), ran('vista','Exposición','exposicion',0.2,3,0.01), ran('vista','Resolución interna','resolucion',0.5,2,0.25), lis('graficos','Límite de píxeles (DPR)','dprMax',[1,1.5,2,3])] },
          { titulo:'Texturas', ico:'material', resetKeys:[['graficos','anisotropia']], filas:[lis('graficos','Anisotropía','anisotropia',[1,2,4,8,16])] },
        ])),
        tarjeta('Suelo y materiales', 'Material base del suelo y visibilidad.', 'cubo', () => abrirVentana('Gráficos · Suelo', ({col,lis,si}) => [
          { titulo:'Suelo', ico:'cubo', resetKeys:[['graficos','suelo'],['graficos','sueloImg'],['graficos','verSuelo']], filas:[col('graficos','Color de suelo','suelo'), lis('graficos','Imagen de suelo','sueloImg',imagenes), si('graficos','Mostrar suelo base','verSuelo')] },
        ])),
      ],

      'Render': () => [
        tarjeta('Postprocesado principal', 'Bloom, SSAO, DOF y anti-aliasing.', 'luz', () => abrirVentana('Render · Postprocesado', ({si,ran}) => [
          { titulo:'Bloom', ico:'luz', resetKeys:[['efectos','bloom'],['efectos','fuerza'],['graficos','umbral'],['graficos','radio']], filas:[si('efectos','Bloom activado','bloom'), ran('efectos','Fuerza','fuerza',0,3,0.01), ran('graficos','Umbral','umbral',0,1,0.01), ran('graficos','Radio','radio',0,1,0.01)] },
          { titulo:'SSAO', ico:'cubo', resetKeys:[['efectos','ssao'],['efectos','ssaoRadio'],['efectos','ssaoIntensidad']], filas:[si('efectos','SSAO activado','ssao'), ran('efectos','Radio','ssaoRadio',0.5,16,0.5), ran('efectos','Intensidad','ssaoIntensidad',0,4,0.1)] },
          { titulo:'DOF', ico:'camara', resetKeys:[['efectos','dof'],['efectos','dofFoco'],['efectos','dofApertura'],['efectos','dofMax']], filas:[si('efectos','DOF activado','dof'), ran('efectos','Distancia de foco','dofFoco',1,200,1), ran('efectos','Apertura','dofApertura',0.00001,0.001,0.00001), ran('efectos','Desenfoque máx.','dofMax',0,0.05,0.001)] },
          { titulo:'Anti-aliasing', ico:'material', resetKeys:[['efectos','fxaa']], filas:[si('efectos','FXAA','fxaa')] },
        ])),
        tarjeta('Color y estilo', 'Viñeta, grano, aberración y color grading.', 'material', () => abrirVentana('Render · Color y estilo', ({si,ran,col}) => [
          { titulo:'Viñeta y película', ico:'material', resetKeys:[['efectos','vineta'],['efectos','vinetaOscuridad'],['efectos','vinetaOffset'],['efectos','grano'],['efectos','aberracion']], filas:[si('efectos','Viñeta','vineta'), ran('efectos','Oscuridad viñeta','vinetaOscuridad',0,2,0.05), ran('efectos','Offset viñeta','vinetaOffset',0,2,0.05), ran('efectos','Grano de película','grano',0,100,1), ran('efectos','Aberración cromática','aberracion',0,100,1)] },
          { titulo:'Color grading', ico:'material', resetKeys:[['efectos','brilloImg'],['efectos','contraste'],['efectos','saturacion'],['efectos','tinte'],['efectos','tinteFuerza']], filas:[ran('efectos','Brillo imagen','brilloImg',-0.5,0.5,0.01), ran('efectos','Contraste','contraste',0.2,2.5,0.01), ran('efectos','Saturación','saturacion',0,2.5,0.01), col('efectos','Tinte de color','tinte'), ran('efectos','Fuerza del tinte','tinteFuerza',0,1,0.01)] },
          { titulo:'Estilo retro', ico:'luz', resetKeys:[['efectos','scanlines'],['efectos','posterizar']], filas:[ran('efectos','Scanlines','scanlines',0,1,0.01), ran('efectos','Posterización (niveles)','posterizar',0,32,1)] },
        ])),
      ],

      'Audio': () => [
        tarjeta('Mezcla', 'Volumen general y canales.', 'audio', () => abrirVentana('Audio · Mezcla', ({ran,si}) => [
          { titulo:'Volumen maestro', ico:'audio', resetKeys:[['audio','maestro'],['audio','silencio']], filas:[ran('audio','Volumen general','maestro',0,1,0.01), si('audio','Silenciar todo','silencio')] },
          { titulo:'Canales', ico:'audio', resetKeys:[['audio','musica'],['audio','efectos']], filas:[ran('audio','Música','musica',0,1,0.01), ran('audio','Efectos','efectos',0,1,0.01)] },
        ])),
        tarjeta('Pruebas de sonido', 'Dispara sonidos de prueba (inmediato).', 'jugar', () => abrirVentana('Audio · Pruebas', () => [
          { titulo:'Probar', ico:'jugar', resetKeys:[], filas:[boton('Probar moneda', () => motor.sonar('moneda', 0.6)), boton('Probar salto', () => motor.sonar('salto', 0.6)), boton('Probar portal', () => motor.sonar('portal', 0.6)), boton('Probar golpe', () => motor.sonar('golpe', 0.6))] },
        ])),
      ],

      'Entrada': () => [
        tarjeta('Ratón y cámara', 'Sensibilidad, inversión y zoom.', 'mover', () => abrirVentana('Entrada · Ratón', ({ran,si,num}) => [
          { titulo:'Ratón', ico:'mover', resetKeys:[['jugador','sensibilidad'],['jugador','invertirY']], filas:[ran('jugador','Sensibilidad','sensibilidad',0.001,0.02,0.001), si('jugador','Invertir eje Y','invertirY')] },
          { titulo:'Zoom / FOV', ico:'camara', resetKeys:[['jugador','zoomMin'],['jugador','zoomMax'],['jugador','fovPrimera']], filas:[num('jugador','Zoom mínimo','zoomMin',1,20,0.5), num('jugador','Zoom máximo','zoomMax',5,80,0.5), ran('jugador','FOV 1ª persona','fovPrimera',50,120,1)] },
        ])),
      ],

      'Rendimiento': () => [
        tarjeta('Límites y rendimiento', 'FPS objetivo y comportamiento en segundo plano.', 'paso', () => abrirVentana('Rendimiento · General', ({lis,si,num}) => [
          { titulo:'FPS', ico:'paso', resetKeys:[['rendimiento','limitarFps'],['rendimiento','fpsObjetivo']], filas:[si('rendimiento','Limitar FPS','limitarFps'), num('rendimiento','FPS objetivo','fpsObjetivo',15,240,1)] },
          { titulo:'Carga y segundo plano', ico:'cubo', resetKeys:[['rendimiento','pausaSegundoPlano'],['rendimiento','preCargarModelos'],['rendimiento','sombrasDinamicas']], filas:[si('rendimiento','Pausar en segundo plano','pausaSegundoPlano'), si('rendimiento','Precargar modelos','preCargarModelos'), si('rendimiento','Sombras dinámicas','sombrasDinamicas')] },
        ])),
      ],

      'Jugabilidad': () => [
        tarjeta('Reglas de juego', 'Dificultad, vidas, HUD y temporizador.', 'jugar', () => abrirVentana('Jugabilidad · Reglas', ({lis,num,si}) => [
          { titulo:'Dificultad', ico:'jugar', resetKeys:[['jugabilidad','dificultad'],['jugabilidad','vidas'],['jugabilidad','reintentos']], filas:[lis('jugabilidad','Dificultad','dificultad',['Fácil','Normal','Difícil','Experto']), num('jugabilidad','Vidas','vidas',1,99,1), si('jugabilidad','Permitir reintentos','reintentos')] },
          { titulo:'HUD y sesión', ico:'escena', resetKeys:[['jugabilidad','autoguardado'],['jugabilidad','tiempoLimite'],['jugabilidad','mostrarHud'],['jugabilidad','mostrarPuntero']], filas:[si('jugabilidad','Autoguardado','autoguardado'), num('jugabilidad','Tiempo límite (s, 0=sin)','tiempoLimite',0,36000,10), si('jugabilidad','Mostrar HUD','mostrarHud'), si('jugabilidad','Mostrar puntero','mostrarPuntero')] },
        ])),
      ],

      'Interfaz': () => [
        tarjeta('Aspecto del editor', 'Escala, densidad y comportamiento de UI.', 'material', () => abrirVentana('Interfaz · Aspecto', ({num,lis,si}) => [
          { titulo:'Escala y densidad', ico:'material', resetKeys:[['interfaz','escalaUi'],['interfaz','densidad'],['interfaz','idioma']], filas:[num('interfaz','Escala UI (%)','escalaUi',75,150,5), lis('interfaz','Densidad','densidad',['compacta','comoda','amplia']), lis('interfaz','Idioma','idioma',['es','en'])] },
          { titulo:'Comportamiento', ico:'cubo', resetKeys:[['interfaz','animacionesUi'],['interfaz','mostrarConsejos'],['interfaz','confirmarBorrado']], filas:[si('interfaz','Animaciones de UI','animacionesUi'), si('interfaz','Mostrar consejos','mostrarConsejos'), si('interfaz','Confirmar al borrar','confirmarBorrado')] },
        ])),
      ],

      'Depuración': () => [
        tarjeta('Diagnóstico y overlays', 'Stats, colisiones y ayudas visuales.', 'paso', () => abrirVentana('Depuración · Diagnóstico', ({si}) => [
          { titulo:'Rendimiento', ico:'paso', resetKeys:[['depuracion','mostrarFps']], filas:[si('depuracion','Mostrar estadísticas','mostrarFps')] },
          { titulo:'Visualización', ico:'escena', resetKeys:[['depuracion','mostrarFisicas'],['depuracion','mostrarLuces'],['depuracion','mostrarEjes']], filas:[si('depuracion','Mostrar colisiones/físicas','mostrarFisicas'), si('depuracion','Mostrar ayudas de luces','mostrarLuces'), si('depuracion','Mostrar ejes/orientación','mostrarEjes')] },
          { titulo:'Comportamiento', ico:'cubo', resetKeys:[['depuracion','pausaAlPerderFoco']], filas:[si('depuracion','Pausar juego al perder foco','pausaAlPerderFoco')] },
        ])),
        tarjeta('Acciones de diagnóstico', 'Herramientas rápidas.', 'script', () => abrirVentana('Depuración · Acciones', () => [
          { titulo:'Acciones', ico:'script', resetKeys:[], filas:[boton('Limpiar consola', () => { $('mensajes').innerHTML=''; }), boton('Volcar ajustes a consola', () => motor.registrar('info', JSON.stringify(motor.ajustes, null, 2))), boton('Volcar renderer info', () => motor.registrar('info', JSON.stringify(motor.renderer?.info?.render ?? {}, null, 2)))] },
        ])),
      ],
    };

    // helper for preset buttons inside dialog (they mutate borrador captured by closure in abrirVentana via global-ish hack)
    function borradorQuick(){ return window.__gladosBorrador || A; }
    function borradorVals(path, val){ const b=window.__gladosBorrador; if(!b) return; if(path[0]) b[path[0]][path[1]]=val; else b[path[1]]=val; }
    // Patch abrirVentana to expose borrador for preset buttons
    const _abrirVentana = abrirVentana;
    // monkey patch by wrapping: expose on window during dialog lifetime
    // (simple approach: override abrirVentana)
    // Actually easier: redefine abrirVentana below to set window.__gladosBorrador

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
