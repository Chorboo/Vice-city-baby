// Pantalla de proyectos que se muestra antes de abrir el editor.
import { el, boton } from './ui.js';

export async function elegirProyecto() {
  if (!window.disco?.listar) return;
  let directo = false;
  try { directo = sessionStorage.getItem('directo'); sessionStorage.removeItem('directo'); } catch {}
  if (directo) return;
  const proyectos = await window.disco.listar();
  await new Promise(entrar => {
    const abrir = async accion => {
      try { if (await accion() === false) return; pantalla.remove(); entrar(); }
      catch (e) { error.textContent = e.message.replace(/^.*?Error: /, ''); }
    };
    const error = el('p', { class: 'in-error' });
    const nombre = el('input', { type: 'text', placeholder: 'Nombre del proyecto nuevo' });
    const crear = () => nombre.value.trim() ? abrir(() => window.disco.nuevo(nombre.value.trim())) : nombre.focus();
    nombre.onkeydown = e => { if (e.key === 'Enter') crear(); };
    const lista = el('div', { class: 'in-lista' });
    const pintar = q => lista.replaceChildren(...proyectos.filter(p => p.nombre.toLowerCase().includes(q)).map(p =>
      el('button', { class: 'in-fila', onclick: () => abrir(() => window.disco.usar(p.ruta)) },
        el('strong', {}, p.nombre), el('span', {}, `${p.objetos} objetos`), el('span', {}, new Date(p.fecha).toLocaleString()), el('small', {}, p.ruta))));
    const pantalla = el('div', { id: 'inicio' },
      el('aside', {}, el('h1', {}, 'Glados'), el('p', {}, 'Elige en qué vas a trabajar.'), nombre, boton('Crear proyecto', crear),
        boton('Abrir otra carpeta…', () => abrir(() => window.disco.elegir())), error),
      el('main', {}, el('input', { type: 'search', placeholder: 'Buscar proyecto', oninput: e => pintar(e.target.value.toLowerCase()) }), lista));
    pintar('');
    if (!proyectos.length) lista.append(el('p', {}, 'Aún no hay proyectos guardados. Crea el primero a la izquierda.'));
    document.body.append(pantalla);
  });
}
