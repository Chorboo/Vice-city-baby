// Asistente de IA: responde sobre el motor y propone objetos o scripts que tú decides aplicar.
import { $, el, boton, pedir } from './ui.js';

const guia = `Eres el asistente de Glados, un motor de juegos 3D hecho con Three.js. Responde en español y con brevedad.
Todo es un objeto, incluidos Jugador, Cámara y el Suelo (etiqueta "plataforma"). El eje Y apunta arriba y la cima del suelo está en y=0.
Para crear objetos añade un bloque \`\`\`json con una lista. Campos: nombre, forma (caja, esfera, cilindro, capsula, cono, toro), x, y, z, ancho, alto, fondo, color, dinamico, solido, comportamiento (girar, flotar, moneda, enemigo, peligro, trampolin, meta), etiqueta.
Para programar el objeto seleccionado añade un bloque \`\`\`js. Variables: objeto, dt, objetos, personaje, teclas, estado, api (registrar, buscar, crear, destruir, mensaje, sumar, danar, impulsar, distancia).`;

export function montarIA(ed) {
  const { motor } = ed, historial = [];
  const chat = el('div', { class: 'ia-chat' }, el('p', { class: 'aviso' }, 'Pide ayuda, una parte del nivel o un script para el objeto seleccionado.'));
  const texto = el('textarea', { placeholder: 'Ej.: haz una escalera de plataformas hasta una meta', rows: 3 });
  const enviar = boton('Preguntar', preguntar);
  const panel = el('div', { id: 'ia', hidden: true }, chat, texto, el('div', { class: 'ia-pie' },
    boton('Clave API', async () => { const k = await pedir('Clave de la API de Anthropic'); if (k) { await window.disco.ia.clave(k); ed.avisar('Clave guardada'); } }), enviar));
  $('p-inspector').append(panel);
  const pestanas = ['Inspector', 'Escena', 'IA'].map((n, i) => el('span', { class: 'pestana' + (i ? '' : ' activa'), onclick: () => {
    ver(i);
    if (i === 1) ed.verAjuste(ultimo);
    else if (i === 0) { ed.ajuste = null; ed.refrescar(); }
  } }, n));
  let ultimo = 'Mundo';
  const ver = i => { pestanas.forEach((p, j) => p.classList.toggle('activa', i === j)); $('inspector').hidden = i === 2; panel.hidden = i !== 2; };
  ed.alPintarInspector = () => {
    if (!panel.hidden) return;
    const escena = !ed.sel.length && ['Mundo', 'Iluminación', 'Gráficos'].includes(ed.ajuste);
    ver(escena ? 1 : 0);
    if (!escena) return;
    ultimo = ed.ajuste;
    $('inspector').prepend(el('div', { class: 'barra' }, ...['Mundo', 'Iluminación', 'Gráficos'].map(n => {
      const b = boton(n, () => ed.verAjuste(n)); b.classList.toggle('activo', n === ultimo); return b;
    })));
  };
  $('t-inspector').firstChild.replaceWith(...pestanas);
  texto.onkeydown = e => { if (e.key === 'Enter' && !e.shiftKey) { e.preventDefault(); preguntar(); } };

  const escribir = (clase, t) => { const d = el('div', { class: 'ia-msg ' + clase }, t); chat.append(d); chat.scrollTop = chat.scrollHeight; return d; };

  function acciones(respuesta, caja) {
    for (const [, tipo, codigo] of respuesta.matchAll(/```(json|js)\n([\s\S]*?)```/g)) {
      if (tipo === 'json') caja.append(boton('Crear estos objetos', () => {
        try {
          if (motor.jugando) return ed.avisar('Para el juego antes de crear');
          // Solo datos: se descartan campos que ejecutan código o sustituyen objetos base
          const nuevos = [].concat(JSON.parse(codigo)).map(({ uid, tipo, scripts, ...d }) => motor.crear({ ...d, nombre: ed.nombreLibre(d.nombre ?? 'Objeto') })).filter(Boolean);
          ed.seleccionar(nuevos); ed.anotar('Crear con IA');
        } catch (e) { motor.registrar('error', 'La IA devolvió datos no válidos: ' + e.message); }
      }));
      else caja.append(boton('Añadir script a la selección', () => {
        const o = ed.activo;
        if (!o) return ed.avisar('Selecciona un objeto primero');
        const ruta = ed.proyecto.rutaLibre('scripts/ia', '.js');
        motor.archivos['scripts/'] ??= '';
        motor.archivos[ruta] = codigo;
        o.scripts = [...o.scripts, ruta];
        ed.proyecto.pintar(); ed.proyecto.editar(ruta); ed.refrescar(); ed.anotar('Script de IA');
      }));
    }
  }

  async function preguntar() {
    const q = texto.value.trim();
    if (!q || enviar.disabled) return;
    if (!window.disco?.ia) return ed.avisar('La IA solo funciona en la aplicación de escritorio');
    escribir('yo', q); texto.value = ''; enviar.disabled = true;
    const espera = escribir('bot', 'Pensando…');
    const escena = motor.objetos.slice(0, 80).map(o => `${o.nombre} (${o.forma}) ${[o.x, o.y, o.z].map(v => v.toFixed(1))}`).join('; ');
    historial.push({ role: 'user', content: q });
    try {
      const r = await window.disco.ia.preguntar(`${guia}\nEscena: ${escena}\nSeleccionado: ${ed.activo?.nombre ?? 'ninguno'}`, historial.slice(-9));
      historial.push({ role: 'assistant', content: r });
      espera.textContent = r;
      acciones(r, espera);
    } catch (e) {
      historial.pop();
      espera.textContent = e.message.replace(/^Error invoking remote method '[^']+': (Error: )?/, '');
      texto.value = q;
    }
    enviar.disabled = false;
  }
}
