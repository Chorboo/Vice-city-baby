// Barra de progreso. fraccion entre 0 y 1; sin fracción, barra en movimiento.
import { el } from './ui.js';
const barra = el('progress', { max: 1 }), texto = el('span', {}), caja = el('div', { id: 'progreso', hidden: true }, texto, barra);
document.body.append(caja);
export const pintado = () => new Promise(ok => setTimeout(ok, 16));
export function progreso(mensaje, fraccion) {
  caja.hidden = false;
  texto.textContent = mensaje + (fraccion === undefined ? '' : ` ${Math.round(fraccion * 100)} %`);
  fraccion === undefined ? barra.removeAttribute('value') : barra.value = fraccion;
}
export const finProgreso = () => { caja.hidden = true; };
// Muestra la barra antes de una tarea que bloquea la ventana
export async function conProgreso(mensaje, tarea) {
  progreso(mensaje); await pintado();
  try { return await tarea(); } finally { finProgreso(); }
}
export const leerArchivo = (f, comoTexto) => new Promise((ok, mal) => {
  const l = new FileReader();
  l.onprogress = e => e.lengthComputable && progreso('Leyendo ' + f.name, e.loaded / e.total);
  l.onload = () => ok(l.result); l.onerror = () => mal(l.error);
  comoTexto ? l.readAsText(f) : l.readAsDataURL(f);
});
