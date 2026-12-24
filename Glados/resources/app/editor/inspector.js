// Panel Inspector: propiedades del objeto, de varios objetos, de un archivo o de la escena.
import { formas, comportamientos, texturas, componentesNuevos, porDefecto, tonos, esImagen, esModelo, esAudio, ajustesPorDefecto, perfilGrafico } from '../runtime.js';
import { $, el, boton, menu, pedir, campo, vector, componente, dialogo, icono } from './ui.js';
import { accionesBase, escaladores } from '../runtime.js';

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

  const adjuntarPlantilla = async (o, nombre, codigo) => {
    const base = (o.nombre || 'objeto').replace(/[^\p{L}\p{N}]/gu, '_').toLowerCase();
    const ruta = ed.proyecto.rutaLibre(`scripts/${base}-${nombre}`, '.js');
    motor.archivos['scripts/'] ??= '';
    motor.archivos[ruta] = '// @objeto\n'+codigo;
    o.scripts ??= [];
    if (!o.scripts.includes(ruta)) o.scripts.push(ruta);
    ed.proyecto.pintar();
    ed.proyecto.editar(ruta);
  };
  function asignaciones(o) {
    const global = motor.ajustes.entrada;
    const mapa = structuredClone(o ? o.acciones ?? {} : global.acciones);
    const filas = el('div'), aviso = el('div',{class:'aviso'});
    const nuevo = el('input',{placeholder:'Ej. abrirPuerta'});
    let captura;
    const pintar = () => {
      captura = null;
      filas.replaceChildren();
      const lista = o ? {...global.acciones,...mapa} : mapa;
      for (const [n,[k,b]] of Object.entries(lista)) {
        const tecla = boton(k || 'Sin tecla',()=>{ captura={n,b,tecla}; tecla.textContent='Pulsa una tecla…'; });
        const pad=el('select',{onchange:()=>{ mapa[n]=[k,+pad.value]; pintar(); }});
        for(let i=-1;i<32;i++) pad.add(new Option(i<0?'Sin mando':`B${i} ${['A / ×','B / ○','X / □','Y / △','LB','RB','LT','RT','Select','Start · pausa','L3','R3','↑','↓','←','→'][i]??''}`,i));
        pad.value=b;
        pad.options[10].disabled=true;
        const fila=el('div',{style:'display:grid;grid-template-columns:1fr 145px 120px 90px;gap:6px;margin:6px 0;align-items:center'},
          el('span',{},n+(o && !Object.hasOwn(mapa,n)?' · global':'')),tecla,pad,
          boton(o?'Heredar':'Restaurar',()=>{
            if(!o && Object.hasOwn(accionesBase(),n)) mapa[n]=accionesBase()[n]; else delete mapa[n];
            pintar();
          }));
        filas.append(fila);
      }
    };
    const agregar=()=> {
      const n=nuevo.value.trim();
      if(!/^[a-zA-Z][\w]{0,39}$/.test(n) || n in mapa || (o && n in global.acciones)) { aviso.textContent='Usa un nombre nuevo, sin espacios, que empiece por una letra.'; return; }
      mapa[n]=['',-1]; nuevo.value=''; pintar();
    };
    const cuerpo=el('div',{style:'min-width:520px;max-height:65vh;overflow:auto'},
      el('p',{},'Pulsa la tecla para cambiarla. Supr la borra. Start pausa la partida.'),
      el('p',{},'En el script: api.pulsada("abrirPuerta", objeto)'),
      filas,nuevo,boton('Añadir acción',agregar),aviso);
    const d=dialogo(o?'Acciones · '+o.nombre:'Teclado y mando · Proyecto',cuerpo,[['Cancelar'],['Aplicar',()=>{
      if(o) o.acciones=mapa; else global.acciones=mapa;
      ed.anotar('Asignar controles'); ed.refrescar();
    }]]);
    d.addEventListener('keydown',e=>{
      if(!captura || e.code==='Escape') return;
      e.preventDefault(); e.stopPropagation();
      if(e.ctrlKey || e.metaKey || e.repeat) return;
      mapa[captura.n]=[e.code==='Delete'?'':e.code,captura.b]; pintar();
    },true);
    pintar();
  }
  const anadibles = o => [
    ['Script: acción de teclado y mando',()=>adjuntarPlantilla(o,'accion',`// Configura "usar" en Acciones del objeto.\nif (api.pulsada('usar', objeto)) {\n  api.mensaje(objeto.nombre, 2);\n  api.vibrar(100, 0.3);\n}\nif (api.accion('usar', objeto)) objeto.rot[1] += dt;\n`)],
    ['Cuerpo físico dinámico', () => { o.dinamico = true; o.solido = true; }],
    ['Box Collider', () => {
      o.boxCollider ??= { activo: true };
      o.colision = 'caja';
      if (o.tipo !== 'camara') o.solido = true;
    }],
    ['Luz', () => { o.luz = 15; }],
    ['Partículas', () => { o.particulas ??= componentesNuevos.particulas(); motor.montarParticulas(o); }],
    ['Fuente de audio', () => { o.audio ??= componentesNuevos.audio(); }],
    ['Rótulo 3D', () => { o.rotulo ??= componentesNuevos.rotulo(); motor.montarRotulo(o); }],
    ['Generador', () => { o.generador ??= componentesNuevos.generador(); }],
    ['Girar', () => { o.giroY = 1.5; }],
    ['Vaivén', () => { o.vaivenY = 1; }],
    ['Tiempo de vida', () => { o.vidaUtil = 5; }],
    ['Interacción · usar (E por defecto)', () => { o.interaccion ??= { nombre: o.nombre, mensaje: 'No hay nada que hacer aquí.', distancia: 2.5 }; }],
    ...comportamientos.slice(3).map(c => ['Comportamiento: ' + c, () => { o.comportamiento = c; }]),
    ['Script: controlador jugador', () => adjuntarPlantilla(o, 'jugador', `// Controlador por objeto: movimiento WASD, mando, salto y sprint.\nif (objeto.tipo === 'jugador') api.controlarJugador(objeto, dt);\n`)],
    ['Script: girar objeto', () => adjuntarPlantilla(o, 'giro', `// Movimiento independiente de este objeto.\nobjeto.malla.rotation.y += (objeto.props.velocidadGiro ?? 1) * dt;\n`)],
    ['Script: patrulla', () => adjuntarPlantilla(o, 'patrulla', `// Patrulla simple entre dos puntos usando propiedades editables.\nconst origen = objeto.props._origen ??= [objeto.x, objeto.y, objeto.z];\nconst amplitud = Number(objeto.props.amplitud ?? 3), velocidad = Number(objeto.props.velocidad ?? 1);\nobjeto.x = origen[0] + Math.sin(api.tiempo * velocidad) * amplitud;\nobjeto.malla.position.x = objeto.x;\n`)],
    ['Script: interactuar', () => adjuntarPlantilla(o, 'interactuar', `if (api.pulsada('usar', objeto) && api.distancia(objeto, personaje.position) < Number(objeto.props.distancia ?? 3)) {\n  api.mensaje(objeto.props.mensaje ?? 'Interacción', 2);\n}\n`)],
    ['Script nuevo', async () => {
      const n = await pedir('Nombre del script', o.nombre.replace(/[^\p{L}\p{N}]/gu, '_'));
      if (!n) return;
      const ruta = ed.proyecto.rutaLibre('scripts/' + n.replaceAll('/', '-').replace(/\.js$/, ''), '.js');
      motor.archivos['scripts/'] ??= '';
      motor.archivos[ruta] = '// @objeto\n// Variables: objeto, dt, objetos, personaje, teclas, estado, api\nobjeto.malla.rotation.y += dt;\n';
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
    const entradas=boton('Acciones del objeto · teclado y mando',()=>asignaciones(o));
    if (motor.esFijo(o)) return [entradas,...o.scripts.map(ruta=>boton('Editar '+ruta,()=>ed.proyecto.editar(ruta))),...ajuste(o.tipo === 'jugador' ? 'Jugador' : 'Cámara')];
    const n = (nombre, clave, min, max, paso = 0.1, despues) => crearCampo(lista, nombre, 'numero', clave, { min, max, paso }, despues);
    const r = (nombre, clave, min, max, paso = 0.05) => crearCampo(lista, nombre, 'rango', clave, { min, max, paso });
    const c = (nombre, clave) => crearCampo(lista, nombre, 'color', clave);
    const b = (nombre, clave) => crearCampo(lista, nombre, 'booleano', clave);
    const comp = (titulo, filas, ico, quitar, extra = {}) => componente(titulo, filas, { ico, opciones: opcionesComponente(o, titulo, quitar), ...extra });
    const sobre = (dato, nombre, tipo, clave, op, despues = () => {}) =>
      campo(nombre, tipo, () => o[dato][clave], v => { o[dato][clave] = v; despues(o); }, cambiado(nombre), op);

    const partes = [cabecera(lista),entradas];
    if (o.modelo && o.pieza<0) partes.push(comp('Animaciones del modelo',[
      boton('Importar clips FBX / GLB / glTF / BVH',()=>ed.importarClips(o)),
      campo('Al iniciar','lista',()=>o.clipInicial??'',v=>o.clipInicial=v,cambiado('Clip inicial'),{opciones:['',...motor.clips(o)]}),
      campo('Repetir','booleano',()=>o.clipBucle!==false,v=>o.clipBucle=v,cambiado('Bucle')),
      campo('Velocidad','numero',()=>o.clipVelocidad??1,v=>o.clipVelocidad=v,cambiado('Velocidad'),{min:0.01,max:10,paso:0.1}),
      el('div',{class:'aviso'},'Usa un esqueleto compatible. Por script: api.reproducir(objeto, "Correr")')
    ],'jugar'));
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
    if (o.boxCollider) partes.push(comp('Box Collider', [
      campo('Activo', 'booleano', () => o.boxCollider.activo !== false, v => {
        lista.forEach(x => { x.boxCollider ??= { activo: true }; x.boxCollider.activo = v; aplicar(x); });
      }, cambiado('Box Collider')),
      el('div', { class: 'aviso' }, o.tipo === 'camara'
        ? 'Colisión de cámara: se acerca al jugador al detectar paredes y objetos sólidos.'
        : 'Usa la caja del objeto como volumen de colisión.')
    ], 'cubo', () => { lista.forEach(x => { x.boxCollider = null; aplicar(x); }); }));

    const extras = { enemigo: ['velocidad', 'alcance', 'dano'], peligro: ['dano'], curacion: ['dano'], girar: ['velocidad'], flotar: ['velocidad'], moneda: ['velocidad', 'puntos'],
      trampolin: ['fuerza'], acelerador: ['fuerza'], teletransporte: ['destino'], puerta: ['requisito', 'velocidad'], mensaje: ['mensaje'] };
    const textos = { velocidad: 'Velocidad', alcance: 'Radio de detección', dano: o.comportamiento === 'curacion' ? 'Vida que cura' : 'Daño por segundo', fuerza: 'Fuerza', puntos: 'Puntos', requisito: 'Puntos para abrir' };
    partes.push(comp('Comportamiento', [
      campo('Tipo', 'lista', () => o.comportamiento, v => lista.forEach(x => x.comportamiento = v), redibujar('Comportamiento'), { opciones: comportamientos }),
      ...(extras[o.comportamiento] ?? []).map(k => k === 'destino' ? crearCampo(lista, 'Destino', 'lista', k, { opciones: ['', ...motor.objetos.filter(x => x !== o).map(x => x.nombre)] })
        : k === 'mensaje' ? crearCampo(lista, 'Texto', 'texto', k) : n(textos[k], k, 0, 1000, 0.5))
    ], 'jugar', o.comportamiento !== 'ninguno' ? () => lista.forEach(x => x.comportamiento = 'ninguno') : null));
    if (o.interaccion) partes.push(comp('Interacción · usar', [
      sobre('interaccion', 'Nombre', 'texto', 'nombre'),
      sobre('interaccion', 'Mensaje del personaje', 'texto', 'mensaje'),
      sobre('interaccion', 'Distancia', 'numero', 'distancia', { min: 0.5, max: 20, paso: 0.1 })
    ], 'script', () => { o.interaccion = null; }));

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
    A.jugador.inercia ??= 0.1; A.jugador.alturaOjos ??= 1.75; A.jugador.alturaMira ??= 0.9; A.jugador.velocidadAgachado ??= 1.8;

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

  function ajuste(nombre) {
    const A = motor.ajustes;
    const D = () => (motor.__defsAjustesCache ||= (typeof ajustesPorDefecto === 'function' ? ajustesPorDefecto() : null)) || A;
    const copiar = v => JSON.parse(JSON.stringify(v));
    const asegurar = () => {
      const base = typeof ajustesPorDefecto === 'function' ? ajustesPorDefecto() : null;
      if (!base) return;
      for (const k of Object.keys(base)) {
        if (typeof base[k] === 'object' && base[k] && !Array.isArray(base[k])) A[k] = { ...base[k], ...(A[k]||{}) };
        else if (A[k] === undefined) A[k] = base[k];
      }
    };
    asegurar();

    const abrirVentana = (titulo, construir, borrador = copiar(A)) => {
      const defs = (typeof ajustesPorDefecto === 'function' ? ajustesPorDefecto() : copiar(A));
      for (const k of Object.keys(defs)) if (typeof defs[k] === 'object' && defs[k] && !Array.isArray(defs[k])) borrador[k] = { ...defs[k], ...(borrador[k]||{}) };
      window.__gladosBorrador = borrador;
      window.__resetKeys = [];
      const aplicarAhora = () => {
        for (const k of Object.keys(borrador)) {
          if (typeof borrador[k] === 'object' && borrador[k] !== null && !Array.isArray(borrador[k])) A[k] = { ...(A[k]||{}), ...borrador[k] };
          else A[k] = borrador[k];
        }
        motor.aplicarAjustes?.();
        ed.anotar(titulo);
        ed.escena3d?.marcar?.();
        ed.refrescar?.();
        ed.avisar?.(`Cambios aplicados: ${titulo}`);
        delete window.__gladosBorrador;
      };
      const resetear = () => {
        const dfl = (typeof ajustesPorDefecto === 'function' ? ajustesPorDefecto() : {});
        (window.__resetKeys||[]).forEach(([sec,key]) => { if(sec && borrador[sec]) borrador[sec][key]=dfl?.[sec]?.[key]; else borrador[key]=dfl?.[key]; });
        d.close();
        delete window.__gladosBorrador;
        abrirVentana(titulo, construir, copiar(borrador));
        ed.avisar?.('Subconfiguración restablecida (borrador). Pulsa Aplicar cambios para confirmar.');
      };
      const bloques = construir(helpers(borrador));
      const cuerpo = el('div', { class:'ajustes-ventana' }, el('div',{class:'aviso'},'Los cambios no se aplican hasta pulsar "Aplicar cambios".'), el('div',{class:'cuerpo-grid'}, ...bloques));
      const d = dialogo(titulo, cuerpo, [['Cancelar', () => { delete window.__gladosBorrador; }], ['Restablecer', () => { resetear(); }], ['Aplicar cambios', () => { aplicarAhora(); }]]);
      d.addEventListener('close', () => { if (window.__gladosBorrador === borrador) delete window.__gladosBorrador; }, { once:true });
    };

    const helpers = (B) => {
      const reg = (sec,key) => { window.__resetKeys = window.__resetKeys || []; if(!window.__resetKeys.some(x=>x[0]===sec&&x[1]===key)) window.__resetKeys.push([sec,key]); };
      const get = (sec,key) => sec ? B[sec][key] : B[key];
      const set = (sec,key,val) => {
        if (key === 'modoCalidad') perfilGrafico(B, val);
        if(sec) B[sec][key]=val; else B[key]=val;
      };
      const num = (sec, nombre, key, min, max, paso=0.1) => { reg(sec,key); return campo(nombre,'numero',()=>get(sec,key), v=>set(sec,key,v), ()=>{}, {min,max,paso}); };
      const ran = (sec, nombre, key, min, max, paso=0.01) => { reg(sec,key); return campo(nombre,'rango',()=>get(sec,key), v=>set(sec,key,v), ()=>{}, {min,max,paso}); };
      const si  = (sec, nombre, key) => { reg(sec,key); return campo(nombre,'booleano',()=>!!get(sec,key), v=>set(sec,key,!!v), ()=>{}); };
      const col = (sec, nombre, key) => { reg(sec,key); return campo(nombre,'color',()=>get(sec,key), v=>set(sec,key,v), ()=>{}); };
      const txt = (sec, nombre, key) => { reg(sec,key); return campo(nombre,'texto',()=>get(sec,key) ?? '', v=>set(sec,key,v), ()=>{}); };
      const lis = (sec, nombre, key, opciones) => { reg(sec,key); return campo(nombre,'lista',()=>get(sec,key), v=>set(sec,key,v), ()=>{}, {opciones}); };
      return {num,ran,si,col,txt,lis,B};
    };

    const tarjeta = (titulo, desc, icoName, abrir) => {
      const abrirSegura = () => {
        try { abrir(); }
        catch (e) {
          ed.avisar?.(`No se pudo abrir "${titulo}": ${e.message}`);
          motor.registrar?.('error', `Ajustes ${titulo}: ${e.stack || e.message}`);
        }
      };
      return el('div', { class:'componente tarjeta-ajuste' },
        el('div', { class:'titulo', onclick: abrirSegura }, icono(icoName||'cubo'), el('span', {}, titulo), el('span',{class:'hueco'}),
          boton('Abrir', e => { e.stopPropagation(); abrirSegura(); }, { ico:'mover' })),
      el('div', { class:'cuerpo' }, el('div',{class:'aviso'}, desc)));
    };

    const grupo = (titulo, icoName, filas) => componente(titulo, filas, { ico: icoName });

    const imagenes = ['', ...Object.keys(motor.archivos || {}).filter(esImagen)];
    const paneles = {
      'Jugador': () => [
        tarjeta('Movimiento y cuerpo', 'Velocidades, salto visual, escala y vida.', 'persona', () => abrirVentana('Jugador · Movimiento', ({num,ran,si}) => [
          grupo('Movimiento', 'persona', [ran('jugador','Altura cámara','altura',0.4,3,0.05), ran('jugador','Velocidad andando','andar',0.5,20,0.1), ran('jugador','Velocidad corriendo','correr',1,30,0.1), num('jugador','Vida inicial','vida',1,999,1), ran('jugador','Escala personaje','escala',0.2,3,0.05)]),
          grupo('Acciones', 'jugar', [si('jugador','Permitir disparo (Q)','disparo'), si('jugador','Permitir empuje (G)','empuje'), si('jugador','Visible en juego','visible')]),
        ])),
        tarjeta('Cámara y controles', 'Sensibilidad, FOV, zoom y vista.', 'camara', () => abrirVentana('Jugador · Cámara y controles', ({num,ran,si}) => [
          grupo('Control', 'mover', [ran('jugador','Sensibilidad ratón','sensibilidad',0.001,0.02,0.001), si('jugador','Invertir eje Y','invertirY'), si('jugador','Primera persona','primera'), ran('jugador','FOV primera persona','fovPrimera',40,120,1), ran('jugador','Balanceo cámara','bob',0,2,0.05)]),
          grupo('Distancia/zoom', 'camara', [num('jugador','Distancia cámara','distancia',1,60,0.5), num('jugador','Zoom mínimo','zoomMin',1,20,0.5), num('jugador','Zoom máximo','zoomMax',5,80,0.5), num('jugador','Hombro','hombro',-3,3,0.05), ran('jugador','Altura objetivo cámara (% de altura jugador)','alturaMira',0.5,1,0.01), ran('jugador','Altura ojos','alturaOjos',0.5,3,0.05)]),
        ])),
        tarjeta('Punto de inicio y apariencia', 'Spawn, colores y apariencia base.', 'escena', () => abrirVentana('Jugador · Inicio y apariencia', ({num,col,ran}) => [
          grupo('Punto de inicio', 'escena', [num('jugador','Inicio X','inicioX',-9999,9999,0.5), num('jugador','Inicio Y','inicioY',-9999,9999,0.5), num('jugador','Inicio Z','inicioZ',-9999,9999,0.5), boton('Usar posición de la vista', () => { const c = ed.escena3d.centro(); const b=window.__gladosBorrador; if(b){ b.jugador.inicioX=+c.x.toFixed(2); b.jugador.inicioZ=+c.z.toFixed(2); ed.avisar('Posición copiada al borrador.'); } })]),
          grupo('Apariencia', 'material', [col('jugador','Camisa','camisa'), col('jugador','Pantalón','pantalon'), col('jugador','Piel','piel'), ran('jugador','Inercia visual','inercia',0,1,0.01)]),
         ])),
      ],
      'Cámara': () => [
        tarjeta('Cámara general', 'FOV, recorte y comportamiento.', 'camara', () => abrirVentana('Cámara · General', ({num,ran}) => [
          grupo('Lente y recorte', 'camara', [ran(null,'Campo de visión (FOV)','fov',30,120,1), num('vista','Near','near',0.01,10,0.01), num('vista','Far','far',50,10000,10)]),
          grupo('Distancia de dibujado', 'escena', [num('rendimiento','Distancia de dibujado','distanciaDibujado',50,10000,10)]),
        ])),
      ],
      'Entrada': () => [
        tarjeta('Teclado y mando','Configura acciones globales y botones.','mover',()=>asignaciones()),
        tarjeta('Mando y ejes','Zona muerta, dispositivo y flechas.','mover',()=>abrirVentana('Entrada · Mando',({ran,num,si})=>[
          grupo('Mando','mover',[ran('entrada','Zona muerta','zona',0,0.8,0.01),num('entrada','Índice (-1 automático)','indice',-1,15,1),si('entrada','Mover con flechas','flechas')])
        ])),
        tarjeta('Ratón y controles', 'Sensibilidad y opciones de entrada.', 'mover', () => abrirVentana('Entrada · Ratón', ({ran,si,num}) => [
          grupo('Ratón', 'mover', [ran('jugador','Sensibilidad','sensibilidad',0.001,0.02,0.001), si('jugador','Invertir eje Y','invertirY')]),
          grupo('Zoom', 'camara', [num('jugador','Zoom mínimo','zoomMin',1,20,0.5), num('jugador','Zoom máximo','zoomMax',5,80,0.5), ran('jugador','FOV primera persona','fovPrimera',40,120,1)]),
        ])),
      ],
      'Mundo': () => [
        tarjeta('Físicas globales', 'Gravedad, salto, pasos y viento.', 'cubo', () => abrirVentana('Mundo · Físicas', ({num,ran,lis,si}) => [
          grupo('Mundo', 'cubo', [num('mundo','Gravedad','gravedad',-80,0,0.5), num('mundo','Salto','salto',1,30,0.5), ran('mundo','Fricción aire','friccionAire',0,1,0.01), num('mundo','Escala de tiempo','escalaTiempo',0.05,3,0.05)]),
          grupo('Simulación', 'paso', [num('mundo','Pasos máximos','pasosMax',1,20,1), num('mundo','Subpasos','subPasos',1,8,1), num('mundo','Caída límite','caidaLimite',-500,0,1)]),
          grupo('Viento', 'escena', [num('mundo','Viento X','vientoX',-20,20,0.1), num('mundo','Viento Z','vientoZ',-20,20,0.1)]),
          grupo('Físicas avanzadas', 'cubo', [lis('mundo','Unidades','unidades',['metros','centímetros']), num('mundo','Velocidad máxima','velocidadMaxima',1,1000,1), si('mundo','Dormir cuerpos en reposo','dormirFisicas'), num('mundo','Distancia físicas','distanciaFisicas',25,2000,25)]),
        ])),
        tarjeta('Entorno y suelo', 'Fondo, suelo y apariencia base.', 'escena', () => abrirVentana('Mundo · Entorno', ({num,col,si,lis,ran}) => [
          grupo('Fondo', 'escena', [col('vista','Color de fondo','fondo'), lis('graficos','Imagen de cielo','cieloImg',imagenes)]),
          grupo('Suelo', 'cubo', [col('graficos','Color suelo','suelo'), num('graficos','Tamaño suelo','tamanoSuelo',10,2000,10), lis('graficos','Imagen suelo','sueloImg',imagenes), si('graficos','Mostrar suelo','verSuelo'), si('graficos','Mostrar rejilla','rejilla'), col('graficos','Color rejilla','rejillaColor'), ran('graficos','Opacidad rejilla','rejillaOpacidad',0,1,0.01)]),
        ])),
      ],
      'Físicas': () => [
        tarjeta('Cuerpo del jugador', 'Cápsula y escalones.', 'persona', () => abrirVentana('Físicas · Jugador', ({num,ran}) => [
          grupo('Cápsula', 'persona', [num('mundo','Radio cápsula','radio',0.1,2,0.05), num('mundo','Alto cuerpo','altoCuerpo',0.5,4,0.05), num('mundo','Escalón máximo','escalon',0,2,0.05)]),
        ])),
      ],
      'Iluminación': () => [
        tarjeta('Sol y sombras', 'Luz principal, color y calidad de sombras.', 'sol', () => abrirVentana('Iluminación · Sol y sombras', ({num,ran,col,lis,si}) => [
          grupo('Sol', 'sol', [ran(null,'Intensidad sol','sol',0,10,0.05), col('graficos','Color sol','colorSol'), si('vista','Sombras','sombras'), lis('graficos','Tipo de sombra','sombraTipo',['suave','pcf','dura']), lis('graficos','Resolución sombra','sombraTam',[512,1024,2048,4096]), ran('graficos','Suavidad sombra','sombraSuave',0,8,0.1)]),
          grupo('Precisión de sombras','sol',[
            ran('graficos','Radio de cobertura','radioSombras',5,200,1),
            ran('graficos','Sesgo de profundidad','sesgo',-0.005,0.005,0.00005),
            ran('graficos','Sesgo normal','sesgoNormal',0,0.2,0.001)
          ]),
          grupo('Ambiente', 'luz', [ran('graficos','Intensidad ambiente','ambiente',0,4,0.05), col('graficos','Color ambiente','colorAmbiente')]),
        ])),
        tarjeta('Reflejos y entorno (RT/SSR)', 'Reflejos tipo espejo y screen-space reflections.', 'camara', () => abrirVentana('Iluminación · Reflejos', ({si,ran}) => [
          grupo('Reflejos básicos', 'luz', [si('reflejos','Espejo suelo (planar)','espejo'), ran('reflejos','Reflejo suelo','reflejoSuelo',0,1,0.01), ran('reflejos','Entorno (IBL)','entorno',0,2,0.01)]),
           grupo('SSR (ray-tracing aproximado en pantalla)', 'camara', [si('reflejos','Activar SSR','ssr'), ran('reflejos','Fuerza SSR','ssrFuerza',0,1,0.01), ran('reflejos','Distancia máxima SSR','ssrMaxDist',1,100,1), ran('reflejos','Grosor SSR','ssrGrosor',0.001,1,0.001), si('reflejos','Desenfoque SSR','ssrDesenfoque'), el('div',{class:'aviso'},'SSR mejora reflejos en superficies (suelo, metal, agua visual) sin ray tracing por hardware. Cuesta más rendimiento.')]),
         ])),
        tarjeta('Ray tracing hardware y denoiser', 'Controles avanzados para Vulkan KHR / RTX. Los cambios se guardan en el borrador hasta Aplicar cambios.', 'luz', () => abrirVentana('Iluminación · Ray tracing RTX', ({si,ran,num,lis}) => [
          grupo('Pipeline RTX', 'luz', [
            si('raytracing','Activar ray tracing Vulkan','habilitado'), lis('raytracing','Backend','backend',['Vulkan KHR','Raster fallback']),
            lis('raytracing','Resolución y escalado','escalador',ed.escalasRT ?? ['Nativa','75 %','50 %']),
            el('div',{class:'aviso'},ed.escalasRT?.includes('DLSS · Calidad')?'DLSS SR local: la vista Vulkan reconstruye la imagen a resolución de salida. Sustituye la acumulación temporal.':'DLSS SR requiere el módulo local de NVIDIA y una RTX compatible.'),
            si('raytracing','Sombras por rayos','sombras'), si('raytracing','Reflejos por rayos','reflejos'),
            si('raytracing','Previsualizar RTX con SSR','previewSSR'),
            ran('raytracing','Muestras por píxel','muestras',1,8,1), ran('raytracing','Rebotes máximos','rebotes',1,4,1), ran('raytracing','Distancia de rayos','distancia',1,500,1),
            el('div',{class:'aviso aviso-rt'},'Aplica los cambios y abre Herramientas → Vista RTX. La instantánea usa geometría, color base y reflectividad con luz fija. El visor y el juego exportado utilizan WebGL y admiten SSR.'),
          ]),
          grupo('Denoiser temporal', 'camara', [
            si('raytracing','Acumulación temporal (16 muestras de historial)','denoiser'),
            el('div',{class:'aviso'},'Para una RTX 2060 se recomienda 1 muestra, 1 rebote y denoiser activado.'),
          ]),
        ])),
      ],
      'Cielo': () => [
        tarjeta('Cielo y hora', 'Cielo procedural, hora y ciclo.', 'sol', () => abrirVentana('Cielo · Atmósfera', ({si,num,ran}) => [
          grupo('Cielo procedural', 'sol', [si('graficos','Usar cielo procedural','cieloProcedural'), ran('graficos','Turbidez','turbidez',0,20,0.1), ran('graficos','Rayleigh','rayleigh',0,10,0.1), ran('graficos','Mie','mie',0,0.2,0.001), ran('graficos','Dirección Mie','mieDir',0,1,0.01)]),
          grupo('Hora del día', 'sol', [num('efectos','Hora','hora',0,24,0.1), si('efectos','Ciclo día/noche','cicloDia'), ran('efectos','Velocidad ciclo','velocidadDia',0,5,0.05)]),
        ])),
      ],
      'Niebla': () => [
        tarjeta('Niebla', 'Niebla exponencial o lineal.', 'escena', () => abrirVentana('Niebla', ({si,num,col,ran}) => [
          grupo('Niebla', 'escena', [si('vista','Modo lineal','nieblaLineal'), col('vista','Color niebla','nieblaColor'), ran('vista','Densidad (exp)','niebla',0,0.2,0.001), num('vista','Cerca (lineal)','nieblaCerca',0,1000,1), num('vista','Lejos (lineal)','nieblaLejos',1,5000,1)]),
        ])),
      ],
      'Gráficos': () => [
        tarjeta('Calidad y pantalla', 'Resolución, DPR, tono y texturas.', 'luz', () => abrirVentana('Gráficos · Calidad', ({lis,ran,num,si}) => [
          grupo('Imagen', 'camara', [lis('graficos','Mapa de tonos','tono',Object.keys(tonos)), ran('vista','Exposición','exposicion',0.1,1.5,0.01), ran('vista','Resolución manual','resolucion',0.5,2,0.05), lis('graficos','Límite DPR','dprMax',[1,1.5,2,3])]),
          grupo('Escalado','camara',[lis('graficos','Método','escalador',Object.keys(escaladores)),ran('graficos','Nitidez RCAS','nitidezFSR',0,1,0.05),
            el('div',{class:'aviso'},'FSR 1 sustituye la resolución manual. DLSS, FSR 3/4 y XeSS no están disponibles en este renderizador WebGL.')]),
          grupo('Texturas / detalle', 'material', [lis('graficos','Anisotropía','anisotropia',[1,2,4,8,16]), lis('graficos','Filtro textura','filtroTextura',['nearest','bilinear','trilinear','anisotropico']), si('graficos','Mipmaps','mipmaps'), si('graficos','Compresión BC7/ASTC','compresionTexturas'), ran('graficos','Resolución máxima textura','resolucionTextura',256,8192,256), si('rendimiento','Precargar modelos','preCargarModelos'), si('rendimiento','Sombras dinámicas','sombrasDinamicas')]),
          grupo('Iluminación avanzada', 'luz', [si('graficos','Reflection probes','reflectionProbes'), num('graficos','Resolución probes','probeResolucion',64,1024,64), ran('graficos','Actualización probes','probeActualizacion',0,1,0.05), si('graficos','Oclusión por distancia','occlusionDistancia')]),
        ])),
        tarjeta('Calidad rápida (presets)', 'Aplica un preset al borrador y luego pulsa Aplicar cambios.', 'luz', () => abrirVentana('Gráficos · Presets', ({lis}) => [
          grupo('Presets', 'luz', [lis('rendimiento','Modo de calidad','modoCalidad',['Bajo','Medio','Alto','Ultra','Personalizado']),
            el('div', {class:'aviso'}, 'Bajo: 70 % sin sombras. Medio: 85 % y sombras de 1024. Alto: 100 %, sombras de 2048 y bloom. Ultra: sombras de 4096, oclusión ambiental y reflejos SSR.'),
          ]),
        ])),
      ],
      'Render': () => [
         tarjeta('Postprocesado principal', 'Bloom, SSAO, DOF y anti-aliasing.', 'luz', () => abrirVentana('Render · Postprocesado', ({si,ran,lis}) => [
          grupo('Bloom', 'luz', [
            si('efectos','Bloom activado','bloom'), ran('efectos','Fuerza','fuerza',0,1.25,0.01), ran('graficos','Umbral','umbral',1,5,0.01), ran('graficos','Radio','radio',0,1,0.01),
            boton('Corregir sobreexposición', () => {
              const b = window.__gladosBorrador; if (!b) return;
              b.vista.exposicion = 0.8; b.graficos.umbral = 1.2; b.graficos.ambiente = 0.35;
              b.efectos.bloom = false; b.efectos.fuerza = 0.25; b.reflejos.entorno = 0.35;
              ed.avisar('Iluminación equilibrada en el borrador. Pulsa Aplicar cambios.');
            }),
          ]),
          grupo('SSAO / DOF / AA', 'camara', [si('efectos','SSAO','ssao'), ran('efectos','Radio SSAO','ssaoRadio',0.5,16,0.5), ran('efectos','Intensidad SSAO','ssaoIntensidad',0,4,0.1), si('efectos','DOF','dof'), ran('efectos','Foco DOF','dofFoco',1,200,1), ran('efectos','Apertura DOF','dofApertura',0.00001,0.001,0.00001), ran('efectos','Max blur DOF','dofMax',0,0.05,0.001), si('efectos','FXAA','fxaa')]),
          grupo('Sombras avanzadas', 'sol', [si('raytracing','Sombras RT','sombras'), ran('raytracing','Distancia sombras RT','distancia',1,500,1), lis('graficos','Cascadas de sombra','cascadas',[1,2,3,4]), si('graficos','Contact shadows','contactShadows'), ran('graficos','Fuerza contact shadows','contactShadowFuerza',0,2,0.01)]),
        ])),
        tarjeta('Color y estilo visual', 'Gradación de color, nitidez, grano y efectos de película.', 'material', () => abrirVentana('Render · Color y estilo', ({si,ran,col}) => [
          grupo('Color grading', 'material', [ran('efectos','Brillo','brilloImg',-0.5,0.5,0.01), ran('efectos','Contraste','contraste',0.2,2.5,0.01), ran('efectos','Saturación','saturacion',0,2.5,0.01), col('efectos','Tinte','tinte'), ran('efectos','Fuerza tinte','tinteFuerza',0,1,0.01), ran('efectos','Nitidez','nitidez',0,2,0.05)]),
          grupo('Película / retro', 'luz', [si('efectos','Viñeta','vineta'), ran('efectos','Oscuridad viñeta','vinetaOscuridad',0,2,0.05), ran('efectos','Offset viñeta','vinetaOffset',0,2,0.05), ran('efectos','Grano','grano',0,100,1), ran('efectos','Aberración cromática','aberracion',0,100,1), ran('efectos','Scanlines','scanlines',0,1,0.01), ran('efectos','Posterización','posterizar',0,32,1)]),
        ])),
      ],
      'Audio': () => [
         tarjeta('Mezcla', 'Volumen general y canales.', 'audio', () => abrirVentana('Audio · Mezcla', ({ran,si,num}) => [
          grupo('Volumen', 'audio', [ran('audio','Volumen general','maestro',0,1,0.01), ran('audio','Música','musica',0,1,0.01), ran('audio','Efectos','efectos',0,1,0.01), si('audio','Silenciar todo','silencio')]),
          grupo('Audio espacial', 'audio', [si('audio','Audio 3D espacial','espacial'), num('audio','Distancia máxima','distanciaMaxima',1,1000,1), ran('audio','Rolloff','rolloff',0.1,4,0.1), si('audio','Doppler','doppler'), num('audio','Voces máximas','vocesMaximas',4,128,1), si('audio','Baja latencia','latenciaBaja')]),
        ])),
        tarjeta('Pruebas', 'Prueba rápida de sonidos.', 'jugar', () => abrirVentana('Audio · Pruebas', () => [
          grupo('Probar sonidos', 'jugar', [boton('Moneda', () => motor.sonar('moneda',0.6)), boton('Salto', () => motor.sonar('salto',0.6)), boton('Portal', () => motor.sonar('portal',0.6)), boton('Golpe', () => motor.sonar('golpe',0.6))]),
        ])),
      ],
      'Rendimiento': () => [
         tarjeta('Límites y rendimiento', 'FPS y carga.', 'paso', () => abrirVentana('Rendimiento', ({si,num,lis,ran}) => [
          grupo('FPS', 'paso', [si('rendimiento','Limitar FPS','limitarFps'), num('rendimiento','FPS objetivo','fpsObjetivo',15,240,1), si('rendimiento','Pausar en segundo plano','pausaSegundoPlano')]),
          grupo('Carga y calidad', 'cubo', [si('rendimiento','Precargar modelos','preCargarModelos'), si('rendimiento','Liberar assets lejanos','liberarAssets'), si('rendimiento','Sombras dinámicas','sombrasDinamicas'), num('rendimiento','Distancia de dibujado','distanciaDibujado',50,10000,10), lis('rendimiento','Modo de calidad','modoCalidad',['Bajo','Medio','Alto','Ultra','Personalizado'])]),
          grupo('Mapas grandes', 'mapa', [
            si('rendimiento','Culling por distancia','cullingDistancia'), si('rendimiento','Streaming por sectores','streamingSectores'),
            num('rendimiento','Tamaño de sector','tamanoSector',16,512,16), num('rendimiento','Sectores alrededor','sectoresCarga',1,8,1),
            num('rendimiento','Objetos máximos visibles','objetosMaximos',500,100000,500), num('rendimiento','Radio de precarga','precargaRadio',32,2000,16),
            num('rendimiento','Distancia de físicas','fisicasDistancia',25,2000,25),
          ]),
          grupo('GPU y geometría', 'material', [
            si('rendimiento','Instancing automático','instancing'), si('rendimiento','Agrupar geometría estática','agruparGeometria'),
            si('rendimiento','Resolución adaptativa','calidadAdaptativa'), num('rendimiento','FPS mínimo adaptativo','fpsMinimo',15,120,1),
            ran('rendimiento','Resolución mínima','resolucionMinima',0.25,1,0.05),
            num('rendimiento','Distancia sombras','sombrasDistancia',10,2000,10), num('rendimiento','Distancia reflejos','reflejosDistancia',10,1000,10),
          ]),
          grupo('Perfil rápido', 'paso', [
            boton('Optimizar para mapa grande', () => {
              const b = window.__gladosBorrador; if (!b) return;
              Object.assign(b.rendimiento, { cullingDistancia: true, streamingSectores: true, tamanoSector: 64, sectoresCarga: 2, objetosMaximos: 12000, liberarAssets: true, calidadAdaptativa: true, fpsMinimo: 30, resolucionMinima: 0.6, sombrasDistancia: 100, reflejosDistancia: 40 });
              Object.assign(b.vista, { resolucion: 0.8 });
              Object.assign(b.raytracing, { muestras: 1, rebotes: 1, previewSSR: false });
              ed.avisar('Perfil de mapa grande cargado. Pulsa Aplicar cambios.');
            }),
            boton('Desactivar efectos caros', () => {
              const b = window.__gladosBorrador; if (!b) return;
              Object.assign(b.efectos, { bloom: false, ssao: false, dof: false });
              Object.assign(b.reflejos, { ssr: false, espejo: false });
              Object.assign(b.raytracing, { previewSSR: false });
              ed.avisar('Efectos caros desactivados en el borrador.');
            }),
          ]),
        ])),
      ],
      'Jugabilidad': () => [
        tarjeta('Reglas de juego', 'Dificultad, HUD y flujo.', 'jugar', () => abrirVentana('Jugabilidad', ({lis,num,si,ran}) => [
          grupo('Reglas', 'jugar', [lis('jugabilidad','Dificultad','dificultad',['Fácil','Normal','Difícil','Experto']), num('jugabilidad','Vidas','vidas',1,99,1), si('jugabilidad','Reintentos','reintentos'), num('jugabilidad','Tiempo límite (0=sin)','tiempoLimite',0,36000,10)]),
          grupo('HUD / sesión', 'escena', [si('jugabilidad','Mostrar HUD','mostrarHud'), si('jugabilidad','Mostrar puntero','mostrarPuntero'), si('jugabilidad','Autoguardado','autoguardado')]),
          grupo('Experiencia', 'jugar', [si('jugabilidad','Checkpoints','checkpoints'), si('jugabilidad','Guardado manual','guardadoManual'), si('jugabilidad','Daño por caída','danoCaida'), ran('jugabilidad','Multiplicador de daño','multiplicadorDano',0,5,0.05), si('jugabilidad','Cámara suave','camaraSuave'), si('jugabilidad','Vibración mando','vibracion')]),
        ])),
      ],
      'Interfaz': () => [
        tarjeta('Interfaz del editor', 'Escala, densidad y comportamiento.', 'material', () => abrirVentana('Interfaz', ({num,lis,si}) => [
          grupo('Aspecto', 'material', [num('interfaz','Escala UI (%)','escalaUi',75,160,5), lis('interfaz','Densidad','densidad',['compacta','comoda','amplia']), lis('interfaz','Idioma','idioma',['es','en'])]),
          grupo('Comportamiento', 'cubo', [si('interfaz','Animaciones UI','animacionesUi'), si('interfaz','Mostrar consejos','mostrarConsejos'), si('interfaz','Confirmar al borrar','confirmarBorrado')]),
          grupo('Accesibilidad', 'material', [lis('interfaz','Contraste','contraste',['normal','alto']), num('interfaz','Escala de texto (%)','escalaTexto',75,200,5), si('interfaz','Respetar área segura','interfazSegura')]),
        ])),
      ],
      'Depuración': () => [
        tarjeta('Diagnóstico', 'Overlays y utilidades.', 'paso', () => abrirVentana('Depuración', ({si}) => [
          grupo('Overlays', 'paso', [si('depuracion','Mostrar FPS/stats','mostrarFps'), si('depuracion','Mostrar físicas','mostrarFisicas'), si('depuracion','Mostrar luces','mostrarLuces'), si('depuracion','Mostrar ejes','mostrarEjes'), si('depuracion','Pausar al perder foco','pausaAlPerderFoco')]),
          grupo('Acciones', 'script', [boton('Limpiar consola', () => { $('mensajes').innerHTML=''; }), boton('Volcar ajustes', () => motor.registrar('info', JSON.stringify(motor.ajustes, null, 2))), boton('Volcar renderer info', () => motor.registrar('info', JSON.stringify(motor.renderer?.info?.render ?? {}, null, 2)))]),
        ])),
      ],
    };

    const lista = paneles[nombre];
    if (!lista) return [el('div', { class: 'aviso' }, 'Sin ajustes para esta categoría.')];
    return [el('div', { class: 'cabecera-objeto' }, el('strong', { style: 'grid-column:1/-1' }, 'Ajustes: ' + nombre)),
      el('div', { class: 'aviso' }, 'Abre una subconfiguración en ventana aparte. Los cambios se aplican solo con "Aplicar cambios".'),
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
      boton('Añadir como modelo completo', () => ed.proyecto.soltarEnEscena(ruta)), boton('Añadir como mapa', () => ed.proyecto.soltarEnEscena(ruta, null, true))));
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

  function abrir(nombre, indice = 0) {
    if (motor.jugando) return ed.avisar('Pulsa Esc para configurar la partida.');
    ajuste(nombre).filter(n => n.classList.contains('tarjeta-ajuste'))[indice]?.querySelector('button').click();
  }
  return { pintar, sincronizar, menuComponentes, abrir };
}
