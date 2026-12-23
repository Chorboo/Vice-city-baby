// Piezas de interfaz: elementos, iconos, menús, diálogos y campos del inspector.
export const $ = id => document.getElementById(id);

export function el(etiqueta, props = {}, ...hijos) {
  const e = document.createElement(etiqueta);
  for (const [k, v] of Object.entries(props)) {
    if (k === 'class') e.className = v;
    else if (k.startsWith('on') || k in e) e[k] = v;
    else e.setAttribute(k, v);
  }
  e.append(...hijos.filter(h => h !== null && h !== undefined && h !== false));
  return e;
}

const trazos = {
  mano: 'M5 8V3.5a1 1 0 012 0V7V2.5a1 1 0 012 0V7V3a1 1 0 012 0v5V5a1 1 0 012 0v5c0 3-2 5-4.500 5S5 13 3 9c0-1.500 1-1.500 2-1',
  mover: 'M8 1v14M1 8h14M6 3l2-2 2 2M6 13l2 2 2-2M3 6L1 8l2 2M13 6l2 2-2 2',
  rotar: 'M13.500 8a5.500 5.500 0 11-2-4.300M12 1v3.200H8.800',
  escalar: 'M2 14V9M2 14h5M2 14l6-6M9 2h5v5M14 2l-4 4',
  todo: 'M8 1v14M1 8h14M4 4h8v8H4z',
  jugar: 'M4 2l9 6-9 6z', pausa: 'M5 2v12M11 2v12', paso: 'M3 2l8 6-8 6zM13 2v12', parar: 'M3 3h10v10H3z',
  ojo: 'M1 8s2.500-4.500 7-4.500S15 8 15 8s-2.500 4.500-7 4.500S1 8 1 8zM8 6a2 2 0 100 4 2 2 0 000-4z',
  candado: 'M4 7h8v7H4zM5.500 7V5a2.500 2.500 0 015 0v2',
  cubo: 'M8 1l6 3.500v7L8 15l-6-3.500v-7zM2 4.500L8 8l6-3.500M8 8v7',
  luz: 'M8 2a4 4 0 00-2 7.500V11h4V9.500A4 4 0 008 2zM6 13h4M7 15h2',
  vacio: 'M8 2v4M8 10v4M2 8h4M10 8h4',
  carpeta: 'M1.500 3.500h5l1.500 2h6.500v8h-13z',
  script: 'M3 1.500h7l3 3v10H3zM10 1.500v3h3M5.500 8L4.500 9.500l1 1.500M9.500 8l1 1.500-1 1.500',
  archivo: 'M3 1.500h7l3 3v10H3zM10 1.500v3h3',
  audio: 'M2 6h3l4-3.500v11L5 10H2zM11.500 5.500a3.500 3.500 0 010 5',
  material: 'M8 2a6 6 0 100 12A6 6 0 008 2zM5.500 6a3 3 0 012-1.700',
  prefab: 'M8 1l6 3.500v7L8 15l-6-3.500v-7z M5 6.500L8 8l3-1.500M8 8v4',
  escena: 'M2 13l4-6 3 4 2-2.500 3 4.500zM11 3.500a1.500 1.500 0 100 .1',
  sol: 'M8 5a3 3 0 100 6 3 3 0 000-6zM8 1v2M8 13v2M1 8h2M13 8h2M3 3l1.500 1.500M11.500 11.500L13 13M3 13l1.500-1.500M11.500 4.500L13 3',
  persona: 'M8 2a2.500 2.500 0 100 5 2.500 2.500 0 000-5zM3 15c0-7 10-7 10 0',
  camara: 'M1.500 5h9v7h-9zM10.500 8l4-2.500v6l-4-2.500',
  mas: 'M8 3v10M3 8h10', menu: 'M3 4h10M3 8h10M3 12h10', rejilla: 'M2 2h12v12H2zM6 2v12M10 2v12M2 6h12M2 10h12'
};
export function icono(nombre) {
  const s = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  s.setAttribute('viewBox', '0 0 16 16');
  s.setAttribute('class', 'ico');
  const p = document.createElementNS('http://www.w3.org/2000/svg', 'path');
  p.setAttribute('d', trazos[nombre] ?? trazos.archivo);
  s.append(p);
  return s;
}

export function boton(texto, accion, { ico, titulo } = {}) {
  return el('button', { type: 'button', title: titulo ?? '', onclick: e => { e.currentTarget.blur(); accion(e); } },
    ico ? icono(ico) : null, texto || null);
}

let menuAbierto = null;
export function cerrarMenu() { menuAbierto?.remove(); menuAbierto = null; }
// entradas: [texto, accion, atajo] o '-' para separar
export function menu(x, y, entradas) {
  cerrarMenu();
  const m = el('div', { class: 'menu' });
  for (const e of entradas) {
    if (e === '-') { m.append(el('hr')); continue; }
    const [texto, accion, atajo] = e;
    m.append(el('div', { onclick: () => { cerrarMenu(); accion(); } }, el('span', {}, texto), atajo ? el('small', {}, atajo) : null));
  }
  document.body.append(m);
  m.style.left = Math.max(0, Math.min(x, innerWidth - m.offsetWidth - 4)) + 'px';
  m.style.top = Math.max(0, Math.min(y, innerHeight - m.offsetHeight - 4)) + 'px';
  menuAbierto = m;
}
export const menuBajo = (elemento, entradas) => { const r = elemento.getBoundingClientRect(); menu(r.left, r.bottom, entradas); };
addEventListener('pointerdown', e => { if (menuAbierto && !menuAbierto.contains(e.target)) cerrarMenu(); }, true);

export function dialogo(titulo, cuerpo, botones = [['Cerrar']]) {
  const d = el('dialog');
  const pie = el('div', { class: 'botones' }, ...botones.map(([t, f]) => boton(t, () => { if (f?.() !== false) d.close(); })));
  d.append(el('h2', {}, titulo), el('div', { class: 'cuerpo' }, cuerpo), pie);
  d.onclose = () => d.remove();
  document.body.append(d);
  d.showModal();
  return d;
}

// Pide un texto (Electron no tiene prompt)
export function pedir(titulo, valor = '') {
  return new Promise(res => {
    const i = el('input', { type: 'text', value: valor });
    let ok = false;
    const d = dialogo(titulo, i, [['Cancelar'], ['Aceptar', () => { ok = true; }]]);
    i.onkeydown = e => { if (e.key === 'Enter') { ok = true; d.close(); } };
    d.addEventListener('close', () => res(ok ? i.value.trim() : null));
    i.select();
  });
}
export const confirmar = texto => new Promise(res => {
  let ok = false;
  dialogo('Confirmar', texto, [['Cancelar'], ['Aceptar', () => { ok = true; }]]).addEventListener('close', () => res(ok));
});

export function paleta(acciones) {
  const entrada = el('input', { type: 'text', placeholder: 'Buscar una acción u objeto' });
  const lista = el('div', { class: 'opciones' });
  const d = el('dialog', { class: 'paleta' }, el('div', { class: 'cuerpo' }, entrada, lista));
  let visibles = [], indice = 0;
  const ejecutar = a => { d.close(); a[1](); };
  const pintar = () => {
    const q = entrada.value.toLowerCase();
    visibles = acciones.filter(a => a[0].toLowerCase().includes(q)).slice(0, 60);
    indice = Math.max(0, Math.min(indice, visibles.length - 1));
    lista.replaceChildren(...visibles.map((a, i) => el('div', { class: i === indice ? 'sel' : '', onclick: () => ejecutar(a) },
      el('span', {}, a[0]), el('small', {}, a[2] ?? ''))));
    lista.children[indice]?.scrollIntoView({ block: 'nearest' });
  };
  entrada.oninput = () => { indice = 0; pintar(); };
  entrada.onkeydown = e => {
    if (e.key === 'ArrowDown') { indice++; e.preventDefault(); pintar(); }
    if (e.key === 'ArrowUp') { indice--; e.preventDefault(); pintar(); }
    if (e.key === 'Enter' && visibles[indice]) ejecutar(visibles[indice]);
  };
  d.onclose = () => d.remove();
  document.body.append(d);
  pintar();
  d.showModal();
}

const redondear = v => Math.round(v * 1000) / 1000;
// Permite arrastrar una etiqueta para cambiar el número, como en un inspector profesional
function arrastrable(etiqueta, entrada, paso, fin) {
  etiqueta.classList.add('arrastrable');
  etiqueta.onpointerdown = e => {
    e.preventDefault();
    etiqueta.setPointerCapture(e.pointerId);
    const x = e.clientX, v = +entrada.value || 0;
    etiqueta.onpointermove = m => { entrada.value = redondear(v + (m.clientX - x) * paso); entrada.oninput(); };
    etiqueta.onpointerup = () => { etiqueta.onpointermove = etiqueta.onpointerup = null; fin(); };
  };
}
function numero(valor, { min, max, paso = 0.1 }, cambio, fin) {
  const i = el('input', { type: 'number', step: 'any', value: redondear(valor) });
  i.oninput = () => {
    let v = parseFloat(i.value);
    if (!Number.isFinite(v)) return;
    if (min !== undefined) v = Math.max(min, v);
    if (max !== undefined) v = Math.min(max, v);
    cambio(v);
  };
  i.onchange = () => fin();
  return i;
}

// Campo del inspector. get/set leen y escriben el valor; fin se llama al terminar de editar.
export function campo(nombre, tipo, get, set, fin = () => {}, op = {}) {
  const etiqueta = el('label', { title: nombre }, nombre);
  let control;
  if (tipo === 'numero') {
    control = numero(get(), op, set, fin);
    arrastrable(etiqueta, control, op.paso ?? 0.1, fin);
  } else if (tipo === 'rango') {
    const n = numero(get(), op, v => { r.value = v; set(v); }, fin);
    const r = el('input', { type: 'range', min: op.min, max: op.max, step: op.paso ?? 0.05, value: get() });
    r.oninput = () => { n.value = r.value; set(+r.value); };
    r.onchange = fin;
    control = el('div', { class: 'rango' }, r, n);
  } else if (tipo === 'booleano') {
    control = el('input', { type: 'checkbox', checked: !!get(), onchange: e => { set(e.target.checked); fin(); } });
  } else if (tipo === 'color') {
    control = el('input', { type: 'color', value: get(), oninput: e => set(e.target.value), onchange: fin });
  } else if (tipo === 'lista') {
    control = el('select', { onchange: e => { set(e.target.value); fin(); } },
      ...op.opciones.map(o => el('option', { value: o }, o === '' ? '(ninguno)' : o)));
    control.value = get();
  } else {
    control = el('input', { type: 'text', value: get(), oninput: e => set(e.target.value), onchange: fin });
  }
  return el('div', { class: 'campo' }, etiqueta, control);
}

export function vector(nombre, ejes, get, set, fin, op = {}) {
  const fila = el('div', { class: 'vector' });
  ejes.forEach((eje, k) => {
    const i = numero(get(k), op, v => set(k, v), fin);
    i.dataset.eje = k;
    const l = el('label', {}, eje);
    arrastrable(l, i, op.paso ?? 0.05, fin);
    fila.append(l, i);
  });
  return el('div', { class: 'campo', 'data-vector': nombre }, el('label', {}, nombre), fila);
}

const plegados = new Set();
export function componente(titulo, contenido, { ico, activo, alActivar, opciones } = {}) {
  const cuerpo = el('div', { class: 'cuerpo', hidden: plegados.has(titulo) }, ...contenido);
  const cab = el('div', { class: 'titulo', onclick: e => {
    if (e.target.closest('input, button')) return;
    cuerpo.hidden = !cuerpo.hidden;
    plegados[cuerpo.hidden ? 'add' : 'delete'](titulo);
  } }, ico ? icono(ico) : null,
  alActivar ? el('input', { type: 'checkbox', checked: activo, onchange: e => alActivar(e.target.checked) }) : null,
  titulo, el('span', { class: 'hueco' }),
  opciones ? boton('', e => menu(e.clientX, e.clientY, opciones), { ico: 'menu', titulo: 'Opciones del componente' }) : null);
  return el('div', { class: 'componente' }, cab, cuerpo);
}
