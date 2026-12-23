// Panel Jerarquía: árbol de objetos con padres, filtro, visibilidad y bloqueo.
import { $, el, boton, icono, menu } from './ui.js';

const ajustes = [['Mundo', 'escena'], ['Iluminación', 'sol'], ['Gráficos', 'material']];

export function montarJerarquia(ed) {
  const { motor } = ed;
  const plegados = ed.plegados = new Set();
  let visibles = [], ancla = null;
  const buscar = el('input', { type: 'search', placeholder: 'Buscar (nombre o t:etiqueta)', oninput: () => pintar() });
  $('b-jerarquia').append(boton('Crear', e => ed.menuCrear(e.clientX, e.clientY), { ico: 'mas' }), buscar);

  const tipo = o => conHijos.has(o.uid) ? 'carpeta' : o.luz ? 'luz' : o.forma === 'vacio' ? 'vacio' : 'cubo';
  const esDescendiente = (o, posible) => ed.descendientes([o]).includes(posible);

  function emparentar(destino, ids) {
    const movidos = motor.objetos.filter(o => ids.includes(o.uid));
    for (const o of movidos) if (!destino || !esDescendiente(o, destino)) o.padre = destino?.uid ?? '';
    plegados.delete(destino?.uid);
    ed.refrescar();
    ed.anotar('Cambiar padre');
  }

  const opciones = o => [...(o.modelo && o.pieza < 0 ? [['Separar en piezas', () => ed.separar(o.modelo, null, o)]] : []),
    ['Renombrar', () => ed.renombrar(o), 'F2'], ['Duplicar', ed.duplicar, 'Ctrl+D'], ['Copiar', ed.copiar, 'Ctrl+C'], ['Pegar', ed.pegar, 'Ctrl+V'],
    ['Borrar', ed.borrar, 'Supr'], '-', ['Encuadrar', () => ed.escena3d.encuadrar(), 'F'], ['Agrupar', ed.agrupar, 'Ctrl+G'],
    ['Quitar del padre', () => emparentar(null, ed.sel.map(s => s.uid))],
    ['Seleccionar hijos', () => ed.seleccionar(ed.descendientes([o]))],
    ['Guardar como prefab', () => ed.proyecto.crearPrefab()], '-', ['Crear hijo vacío', () => ed.crearPlantilla('Vacío', o)]];

  function fila(o, nivel, hijos) {
    const marca = (clave, ico, titulo) => {
      const b = el('span', { class: 'marca' + (o[clave] ? ' on' : ''), title: titulo, onclick: e => {
        e.stopPropagation();
        o[clave] = !o[clave];
        motor.aplicarAspecto(o);
        ed.refrescar(); ed.anotar(titulo);
      } }, icono(ico));
      return b;
    };
    return el('div', {
      class: 'fila' + (ed.sel.includes(o) ? ' sel' : '') + (!o.activo || o.oculto ? ' apagado' : ''), draggable: true,
      style: `padding-left:${4 + nivel * 13}px`,
      onclick: e => {
        if (e.shiftKey && ancla) {
          const [a, b] = [visibles.indexOf(ancla), visibles.indexOf(o)].sort((x, y) => x - y);
          if (a >= 0) return ed.seleccionar(visibles.slice(a, b + 1));
        }
        ancla = o;
        ed.seleccionar(o, e.ctrlKey || e.metaKey);
      },
      ondblclick: () => ed.escena3d.encuadrar(),
      oncontextmenu: e => { e.preventDefault(); e.stopPropagation(); if (!ed.sel.includes(o)) ed.seleccionar(o); menu(e.clientX, e.clientY, opciones(o)); },
      ondragstart: e => e.dataTransfer.setData('glados/objetos', JSON.stringify((ed.sel.includes(o) ? ed.sel : [o]).map(s => s.uid))),
      ondragover: e => { if (e.dataTransfer.types.includes('glados/objetos')) { e.preventDefault(); e.currentTarget.classList.add('soltar'); } },
      ondragleave: e => e.currentTarget.classList.remove('soltar'),
      ondrop: e => { e.preventDefault(); e.stopPropagation(); emparentar(o, JSON.parse(e.dataTransfer.getData('glados/objetos') || '[]')); }
    },
    el('span', { class: 'plegar', onclick: e => { e.stopPropagation(); plegados.has(o.uid) ? plegados.delete(o.uid) : plegados.add(o.uid); pintar(); } },
      hijos ? (plegados.has(o.uid) ? '\u25B8' : '\u25BE') : ''),
    icono(tipo(o)), el('span', { class: 'nombre' }, o.nombre), marca('bloqueado', 'candado', 'Bloquear'), marca('oculto', 'ojo', 'Ocultar'));
  }

  let conHijos = new Set(), limite = 300;
  function pintar() {
    conHijos = new Set(motor.objetos.map(o => o.padre));
    const q = buscar.value.trim().toLowerCase();
    const filas = [];
    visibles = [];
    if (q) {
      for (const o of motor.objetos) {
        if (!(q.startsWith('t:') ? o.etiqueta.toLowerCase().includes(q.slice(2)) : o.nombre.toLowerCase().includes(q))) continue;
        visibles.push(o); filas.push(fila(o, 0, false));
      }
    } else {
      const uids = new Set(motor.objetos.map(o => o.uid)), hijos = new Map();
      for (const o of motor.objetos) {
        const p = uids.has(o.padre) ? o.padre : '';
        if (!hijos.has(p)) hijos.set(p, []);
        hijos.get(p).push(o);
      }
      const vistos = new Set();
      const recorrer = (p, nivel) => {
        for (const o of hijos.get(p) ?? []) {
          if (vistos.has(o)) continue;
          vistos.add(o); visibles.push(o);
          filas.push(fila(o, nivel, hijos.has(o.uid)));
          if (!plegados.has(o.uid)) recorrer(o.uid, nivel + 1);
        }
      };
      recorrer('', 0);
    }
    $('jerarquia').replaceChildren(...filas.slice(0, limite), ...(filas.length > limite
      ? [boton(`Mostrar más (${filas.length - limite} ocultos)`, () => { limite += 300; pintar(); })] : []));
    $('p-info').textContent = `${motor.objetos.length} objetos, ${ed.sel.length} seleccionado(s)`;
  }

  const zona = $('jerarquia');
  zona.ondragover = e => { if (e.dataTransfer.types.includes('glados/objetos')) e.preventDefault(); };
  zona.ondrop = e => { e.preventDefault(); const d = e.dataTransfer.getData('glados/objetos'); if (d) emparentar(null, JSON.parse(d)); };
  zona.onclick = e => { if (e.target === zona) ed.seleccionar([]); };
  zona.oncontextmenu = e => { e.preventDefault(); ed.menuCrear(e.clientX, e.clientY); };
  return { pintar };
}
