// Animator: clips por objeto con fotogramas clave situados en segundos.
import { $, el, boton, pedir } from './ui.js';
import { muestrear, fotograma } from '../runtime.js';

const curvas = ['suave', 'lineal', 'entrar', 'salir', 'rebote', 'elastico', 'salto'];
const modos = [['bucle', 'En bucle'], ['una', 'Una vez'], ['vaiven', 'Ida y vuelta']];
const inicios = [['jugar', 'Al jugar'], ['tocar', 'Al tocarlo'], ['usar', 'Con la tecla E'], ['script', 'Desde un script']];
// Cada preajuste son cambios sobre el estado actual, repartidos por igual en la duración
const preajustes = {
  Girar: b => [0, 1, 2].map(i => ({ rot: [b.rot[0], b.rot[1] + i * Math.PI, b.rot[2]], suave: 'lineal' })),
  Flotar: b => [{}, { y: b.y + 1 }, {}],
  Latido: b => [{}, { ancho: b.ancho * 1.3, alto: b.alto * 1.3, fondo: b.fondo * 1.3 }, {}],
  Deslizar: b => [{}, { x: b.x + 5 }],
  Saltar: b => [{ suave: 'salir' }, { y: b.y + 2, suave: 'entrar' }, {}],
  'Arcoíris': () => ['#ff4040', '#ffd040', '#40ff70', '#40b0ff', '#c050ff', '#ff4040'].map(color => ({ color })),
  Parpadeo: b => [{}, { opacidad: 0.1, luz: 0 }, {}],
  Aparecer: () => [{ opacidad: 0 }, { opacidad: 1 }]
};

export function montarAnimator(ed) {
  const { motor } = ed, raiz = $('animator');
  let indice = 0, t = 0, cuadro = 0, previo = null;
  const objeto = () => ed.activo && !motor.esFijo(ed.activo) ? ed.activo : null;

  function parar() {
    cancelAnimationFrame(cuadro); cuadro = 0;
    if (previo && motor.objetos.includes(previo)) { previo.rotVista = null; motor.aplicarFisica(previo); motor.aplicarAspecto(previo); }
    previo = null;
  }
  function ver(o, clip) {
    previo = o;
    const v = muestrear(clip, t);
    if (!v) return;
    o.malla.position.set(v.x, v.y, v.z); o.malla.rotation.set(...v.rot); o.malla.scale.set(v.ancho, v.alto, v.fondo);
    const m = o.malla.material;
    m.color.set(v.color); m.opacity = v.opacidad; m.transparent = v.opacidad < 1; m.needsUpdate = true;
    if (o.malla.userData.luz) o.malla.userData.luz.intensity = v.luz;
  }
  function reproducir(o, clip) {
    if (cuadro) { parar(); return pintar(); }
    const inicio = performance.now() - t * 1000;
    const paso = ahora => {
      const s = (ahora - inicio) / 1000, d = clip.duracion;
      t = clip.modo === 'bucle' ? s % d : clip.modo === 'vaiven' ? d - Math.abs(s % (2 * d) - d) : Math.min(s, d);
      ver(o, clip);
      const barra = raiz.querySelector('.an-tiempo');
      if (barra) { barra.value = t; raiz.querySelector('.an-seg').textContent = t.toFixed(2) + ' s'; }
      cuadro = requestAnimationFrame(paso);
    };
    cuadro = requestAnimationFrame(paso);
    pintar();
  }
  const guardar = (o, clips, nombre) => { parar(); o.anims = clips; ed.anotar(nombre); pintar(); };
  const lista = (opciones, valor, cambiar) => {
    const s = el('select', { onchange: e => cambiar(e.target.value) }, ...opciones.map(([v, n]) => el('option', { value: v }, n)));
    s.value = valor;
    return s;
  };

  function pintar() {
    const o = objeto();
    if (previo && previo !== o) parar();
    if (!o) return raiz.replaceChildren(el('div', { class: 'aviso' }, 'Selecciona un objeto de la escena para animarlo.'));
    const clips = structuredClone(o.anims ?? []);
    indice = Math.min(indice, Math.max(0, clips.length - 1));
    const c = clips[indice];
    const nuevo = async () => {
      const n = await pedir('Nombre de la animación', 'Animación ' + (clips.length + 1));
      if (n) { indice = clips.push({ nombre: n, duracion: 2, modo: 'bucle', inicio: 'jugar', claves: [{ t: 0, suave: 'suave', ...fotograma(o) }] }) - 1; t = 0; guardar(o, clips, 'Nueva animación'); }
    };
    const preajuste = lista([['', 'Añadir preajuste…'], ...Object.keys(preajustes).map(k => [k, k])], '', n => {
      const base = fotograma(o), pasos = preajustes[n](base);
      indice = clips.push({ nombre: n, duracion: 2, modo: 'bucle', inicio: 'jugar',
        claves: pasos.map((p, i) => ({ suave: 'suave', ...base, ...p, t: i * 2 / (pasos.length - 1) })) }) - 1;
      t = 0; guardar(o, clips, 'Preajuste ' + n);
    });
    const origen = o.modelo ? `Origen: Blender/modelo (${o.modelo}${o.pieza>=0 ? `, pieza ${o.pieza}` : ''}).` : 'Origen: animaciones creadas en Glados.';
    const arriba = el('div', { class: 'barra' }, el('strong', {}, o.nombre), boton('Nueva animación', nuevo), preajuste,
      boton('Exportar JSON', () => ed.exportarAnimaciones()), boton('Importar JSON', () => ed.importarAnimaciones()));
    if (!c) return raiz.replaceChildren(arriba, el('div', { class: 'aviso' }, origen + ' Sin clips. Puedes crear uno, usar un preajuste, o importar un JSON de animaciones. Si viene de Blender, los clips se cargan al importar el modelo.'),
      el('div', { class:'aviso' }, 'Consejo: para ver de dónde viene una animación importada de Blender, revisa el nombre del clip y el archivo modelo en el Inspector.'));
    const cambiar = (k, v) => { c[k] = v; guardar(o, clips, 'Animación'); };
    arriba.append(lista(clips.map((x, i) => [i, x.nombre]), indice, v => { parar(); indice = +v; t = 0; pintar(); }),
      el('label', {}, 'Segundos ', el('input', { type: 'number', min: 0.1, step: 0.1, value: c.duracion, onchange: e => cambiar('duracion', Math.max(0.1, +e.target.value || 2)) })),
      lista(modos, c.modo, v => cambiar('modo', v)), lista(inicios, c.inicio, v => cambiar('inicio', v)),
      boton('Borrar animación', () => { clips.splice(indice, 1); guardar(o, clips, 'Borrar animación'); }));
    t = Math.min(t, c.duracion);
    const seg = el('span', { class: 'an-seg' }, t.toFixed(2) + ' s');
    const barra = el('input', { type: 'range', class: 'an-tiempo', min: 0, max: c.duracion, step: 0.01, value: t,
      oninput: e => { cancelAnimationFrame(cuadro); cuadro = 0; t = +e.target.value; seg.textContent = t.toFixed(2) + ' s'; ver(o, c); } });
    const controles = el('div', { class: 'barra' },
      boton(cuadro ? 'Detener' : 'Vista previa', () => reproducir(o, c)),
      boton('Grabar fotograma aquí', () => {
        c.claves = c.claves.filter(k => Math.abs(k.t - t) > 0.01).concat({ t: +t.toFixed(2), suave: 'suave', ...fotograma(o) }).sort((a, b) => a.t - b.t);
        guardar(o, clips, 'Grabar fotograma');
      }), barra, seg);
    const filas = c.claves.map((k, i) => el('div', { class: 'an-clave' },
      el('label', {}, 'Segundo ', el('input', { type: 'number', min: 0, max: c.duracion, step: 0.1, value: k.t,
        onchange: e => { k.t = Math.min(c.duracion, Math.max(0, +e.target.value || 0)); c.claves.sort((a, b) => a.t - b.t); guardar(o, clips, 'Mover fotograma'); } })),
      lista(curvas.map(x => [x, x]), k.suave, v => { k.suave = v; guardar(o, clips, 'Curva'); }),
      el('span', {}, `posición ${[k.x, k.y, k.z].map(v => v.toFixed(1)).join(', ')}`), el('input', { type: 'color', value: k.color, onchange: e => { k.color = e.target.value; guardar(o, clips, 'Color de fotograma'); } }),
      boton('Quitar', () => { c.claves.splice(i, 1); guardar(o, clips, 'Quitar fotograma'); })));
    const info = el('div', { class:'aviso' }, `${origen} Clip actual: "${c.nombre}". Inicio: ${c.inicio}. Duración: ${c.duracion}s. Fotogramas: ${c.claves.length}.`);
    raiz.replaceChildren(arriba, info, controles, ...filas);
  }
  $('vista').addEventListener('pointerdown', () => { if (previo) { parar(); pintar(); } }, true);
  return { pintar, parar, get reproduciendo() { return !!cuadro; } };
}
