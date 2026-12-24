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

  function emparentar(destino, ids, antesDeUid = null, alFinal = false) {
    const movidos = motor.objetos.filter(o => ids.includes(o.uid)).filter(o => !destino || !esDescendiente(o, destino));
    if (!movidos.length) return;
    for (const o of movidos) o.padre = destino?.uid ?? '';
    const base = motor.objetos.filter(o => !movidos.includes(o));
    let pos = base.length;
    if (antesDeUid) {
      const ref = base.find(o => o.uid === antesDeUid);
      pos = ref ? base.indexOf(ref) : base.length;
    } else if (alFinal) {
      const hermanos = base.filter(x => (x.padre || '') === ((destino?.uid) || ''));
      const last = hermanos[hermanos.length - 1];
      pos = last ? base.indexOf(last) + 1 : base.length;
    } else if (destino) {
      // soltar dentro: añadir al final de los hijos del destino
      const hermanos = base.filter(x => (x.padre || '') === destino.uid);
      const last = hermanos[hermanos.length - 1];
      pos = last ? base.indexOf(last) + 1 : base.length;
    }
    if (pos < 0) pos = base.length;
    motor.objetos.splice(0, motor.objetos.length, ...base.slice(0, pos), ...movidos, ...base.slice(pos));
    if (destino) plegados.delete(destino.uid);
    ed.refrescar();
    ed.anotar('Cambiar jerarquía');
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
      class: 'fila' + (marcados.has(o) ? ' sel' : '') + (!o.activo || o.oculto ? ' apagado' : ''), draggable: true,
      style: `padding-left:${4 + nivel * 13}px`,
      onclick: e => {
        if (e.shiftKey && ancla) {
          const [a, b] = [visibles.indexOf(ancla), visibles.indexOf(o)].sort((x, y) => x - y);
          if (a >= 0) return ed.seleccionar(visibles.slice(a, b + 1));
        }
        ancla = o;
        ed.seleccionar(o, e.ctrlKey || e.metaKey);
        // Al hacer click, abrir inspector a la derecha
        ed.ajuste = null; ed.archivo = null;
        const tab = document.querySelector('[data-tab="inspector"]');
        if (tab && !tab.classList.contains('activa')) tab.click();
        ed.inspector?.pintar?.();
      },
      ondblclick: () => ed.escena3d.encuadrar(),
      oncontextmenu: e => { e.preventDefault(); e.stopPropagation(); if (!ed.sel.includes(o)) ed.seleccionar(o); menu(e.clientX, e.clientY, opciones(o)); },
      ondragstart: e => { e.dataTransfer.effectAllowed = 'move'; e.dataTransfer.setData('glados/objetos', JSON.stringify((ed.sel.includes(o) ? ed.sel : [o]).map(s => s.uid))); e.currentTarget.classList.add('arrastrando'); },
      ondragend: e => e.currentTarget.classList.remove('arrastrando'),
      ondragover: e => {
        if (!e.dataTransfer.types.includes('glados/objetos')) return;
        e.preventDefault();
        const r = e.currentTarget.getBoundingClientRect();
        const y = e.clientY - r.top;
        e.currentTarget.classList.toggle('soltar-antes', y < r.height * 0.25);
        e.currentTarget.classList.toggle('soltar-despues', y > r.height * 0.75);
        e.currentTarget.classList.toggle('soltar', y >= r.height * 0.25 && y <= r.height * 0.75);
      },
      ondragleave: e => e.currentTarget.classList.remove('soltar','soltar-antes','soltar-despues'),
      ondrop: e => {
        e.preventDefault(); e.stopPropagation();
        const r = e.currentTarget.getBoundingClientRect();
        const y = e.clientY - r.top;
        const ids = JSON.parse(e.dataTransfer.getData('glados/objetos') || '[]');
        e.currentTarget.classList.remove('soltar','soltar-antes','soltar-despues');
        if (y < r.height * 0.25) {
          // reordenar antes de este objeto (mismo padre)
          const padre = motor.objetos.find(p => p.uid === o.padre) ?? null;
          emparentar(padre, ids, o.uid, false);
        } else if (y > r.height * 0.75) {
          // reordenar después de este objeto (mismo padre)
          const padre = motor.objetos.find(p => p.uid === o.padre) ?? null;
          // insertar antes del siguiente hermano; si no hay, al final
          const hermanos = motor.objetos.filter(x => (x.padre || '') === (o.padre || ''));
          const sig = hermanos[hermanos.indexOf(o) + 1];
          if (sig) emparentar(padre, ids, sig.uid, false);
          else emparentar(padre, ids, null, true);
        } else {
          // soltar dentro: convertir en hijo
          plegados.delete(o.uid);
          emparentar(o, ids, null, false);
        }
      }
    },
    el('span', { class: 'plegar', onclick: e => { e.stopPropagation(); plegados.has(o.uid) ? plegados.delete(o.uid) : plegados.add(o.uid); pintar(); } },
      hijos ? (plegados.has(o.uid) ? '\u25B8' : '\u25BE') : ''),
    icono(tipo(o)), el('span', { class: 'nombre' }, o.nombre), marca('bloqueado', 'candado', 'Bloquear'), marca('oculto', 'ojo', 'Ocultar'));
  }

  let conHijos = new Set(), marcados = new Set();
  const alto = 19, margen = 12;
  let niveles=[], primero=-1, ultimo=-1;
  function pintarTramo() {
    const largo=visibles.length;
    const inicio=largo<250?0:Math.max(0,Math.floor(Math.min(zona.scrollTop,Math.max(0,largo*alto-zona.clientHeight))/alto)-margen);
    const fin=largo<250?largo:Math.min(largo,inicio+2*margen+Math.ceil(zona.clientHeight/alto)+1);
    if(primero===inicio && ultimo===fin) return;
    primero=inicio; ultimo=fin;
    const espacio=n=>el('div',{style:`height:${n*alto}px;pointer-events:none`});
    const filas=[];
    if(inicio) filas.push(espacio(inicio));
    for(let i=inicio;i<fin;i++) {
      const o=visibles[i];
      filas.push(fila(o,niveles[i],!buscar.value.trim() && conHijos.has(o.uid)));
    }
    if(fin<largo) filas.push(espacio(largo-fin));
    zona.replaceChildren(...filas);
  }
  function pintar() {
    conHijos = new Set(motor.objetos.map(o => o.padre));
    marcados = new Set(ed.sel);
    const q = buscar.value.trim().toLowerCase();
    niveles=[]; primero=ultimo=-1;
    visibles = [];
    if (q) {
      for (const o of motor.objetos) {
        if (!(q.startsWith('t:') ? o.etiqueta.toLowerCase().includes(q.slice(2)) : o.nombre.toLowerCase().includes(q))) continue;
        visibles.push(o); niveles.push(0);
      }
    } else {
      const uids = new Set(motor.objetos.map(o => o.uid)), hijos = new Map();
      for (const o of motor.objetos) {
        const p = uids.has(o.padre) ? o.padre : '';
        if (!hijos.has(p)) hijos.set(p, []);
        hijos.get(p).push(o);
      }
      const vistos = new Set();
      const pila=[];
      const apilar=(p,nivel)=>{
        const lista=hijos.get(p);
        if(lista) for(let i=lista.length-1;i>=0;i--) pila.push([lista[i],nivel]);
      };
      apilar('',0);
      while(pila.length){
        const [o,nivel]=pila.pop();
        if(vistos.has(o)) continue;
        vistos.add(o); visibles.push(o); niveles.push(nivel);
        if(!plegados.has(o.uid)) apilar(o.uid,nivel+1);
      }
    }
    pintarTramo();
    $('p-info').textContent = `${motor.objetos.length} objetos, ${ed.sel.length} seleccionado(s)`;
  }

  const zona = $('jerarquia');
  zona.style.overflowAnchor='none';
  zona.addEventListener('scroll',pintarTramo,{passive:true});
  new ResizeObserver(pintarTramo).observe(zona);
  zona.ondragover = e => { if (e.dataTransfer.types.includes('glados/objetos')) e.preventDefault(); };
  zona.ondrop = e => { e.preventDefault(); const d = e.dataTransfer.getData('glados/objetos'); if (d) emparentar(null, JSON.parse(d)); };
  zona.onclick = e => { if (e.target === zona) ed.seleccionar([]); };
  zona.oncontextmenu = e => { e.preventDefault(); ed.menuCrear(e.clientX, e.clientY); };
  return { pintar };
}
