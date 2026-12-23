// Objetos listos para usar desde el menú Objeto.
import { componentesNuevos as c } from '../runtime.js';

const una = p => [p];
const cinco = f => [0, 1, 2, 3, 4].map(f);
const gris = '#9a9aa0';

export const plantillas = {
  'Jugador': una({ tipo: 'jugador', nombre: 'Jugador', solido: false, x: 0, y: 1, z: 0 }),
  'Cámara': una({ tipo: 'camara', nombre: 'Cámara', solido: false, x: 0, y: 2, z: 5 }),
  'Suelo': una({ tipo: 'suelo', nombre: 'Suelo', etiqueta: 'plataforma', capa: 'Entorno', estatico: true, y: -1, alto: 2, ancho: 60, fondo: 60, color: '#4d6a58', solido: true }),
  'Vacío': una({ forma: 'vacio', solido: false, y: 1 }),
  'Cubo': una({}), 'Esfera': una({ forma: 'esfera' }), 'Cilindro': una({ forma: 'cilindro' }), 'Cápsula': una({ forma: 'capsula', y: 1, alto: 2 }),
  'Cono': una({ forma: 'cono' }), 'Pirámide': una({ forma: 'piramide' }), 'Toro': una({ forma: 'toro' }), 'Nudo': una({ forma: 'nudo' }),
  'Prisma': una({ forma: 'prisma' }), 'Icosaedro': una({ forma: 'icosaedro' }), 'Dodecaedro': una({ forma: 'dodecaedro' }),
  'Tubo': una({ forma: 'tubo' }), 'Cúpula': una({ forma: 'semiesfera' }), 'Plano': una({ forma: 'plano', y: 0.02, ancho: 4, fondo: 4, color: gris }),
  'Cubo físico': una({ y: 3, dinamico: true }),
  'Pelota': una({ forma: 'esfera', y: 4, dinamico: true, rebote: 0.85, color: '#d8433b' }),
  'Plataforma': una({ y: 1, ancho: 6, alto: 0.4, fondo: 6, color: gris, etiqueta: 'plataforma', estatico: true, capa: 'Entorno' }),
  'Muro': una({ y: 1.5, ancho: 6, alto: 3, fondo: 0.5, textura: 'ladrillos', repetir: 3, capa: 'Entorno' }),
  'Escalera': cinco(i => ({ nombre: 'Escalón', x: i, y: (i + 1) * 0.2, alto: (i + 1) * 0.4, ancho: 1, fondo: 3, color: gris, capa: 'Entorno' })),
  'Torre de cajas': cinco(i => ({ nombre: 'Caja', y: 0.5 + i, dinamico: true, rebote: 0, textura: 'madera' })),
  'Habitación': [
    { nombre: 'Pared norte', z: -5, y: 1.5, ancho: 10, alto: 3, fondo: 0.3, color: gris },
    { nombre: 'Pared oeste', x: -5, y: 1.5, ancho: 0.3, alto: 3, fondo: 10, color: gris },
    { nombre: 'Pared este', x: 5, y: 1.5, ancho: 0.3, alto: 3, fondo: 10, color: gris },
    { nombre: 'Dintel izquierdo', x: -3.25, z: 5, y: 1.5, ancho: 3.5, alto: 3, fondo: 0.3, color: gris },
    { nombre: 'Dintel derecho', x: 3.25, z: 5, y: 1.5, ancho: 3.5, alto: 3, fondo: 0.3, color: gris }],
  'Plataforma flotante': una({ y: 1, ancho: 3, alto: 0.3, fondo: 3, comportamiento: 'flotar' }),
  'Plataforma móvil': una({ y: 1, ancho: 3, alto: 0.3, fondo: 3, vaivenX: 4, ritmo: 1, color: '#5a7fb0' }),
  'Luz puntual': una({ nombre: 'Luz puntual', forma: 'esfera', y: 3, ancho: 0.3, alto: 0.3, fondo: 0.3, color: '#ffeeaa', emision: '#ffcc66', luz: 20, solido: false, sombra: false, capa: 'Luces' }),
  'Fuego': una({ forma: 'vacio', y: 0.3, solido: false, luz: 8, colorLuz: '#ff7722', particulas: { ...c.particulas(), gravedad: 0.3, dispersion: 0.25, velocidad: 1.2 }, capa: 'Efectos' }),
  'Fuente de partículas': una({ forma: 'vacio', y: 0.5, solido: false, particulas: { ...c.particulas(), cantidad: 300, color: '#66bbff', velocidad: 5, gravedad: -6 }, capa: 'Efectos' }),
  'Rótulo': una({ forma: 'vacio', y: 2, solido: false, rotulo: c.rotulo() }),
  'Emisor de sonido': una({ forma: 'vacio', y: 1, solido: false, audio: { ...c.audio(), alIniciar: true, alTocar: false } }),
  'Generador de bolas': una({ forma: 'cilindro', y: 0.25, alto: 0.5, color: '#666a75', generador: c.generador() }),
  'Moneda': una({ forma: 'gema', y: 1, color: '#ffd700', metalico: 1, rugosidad: 0.2, solido: false, comportamiento: 'moneda', audio: c.audio(), capa: 'Jugabilidad' }),
  'Botiquín': una({ y: 0.6, ancho: 0.6, alto: 0.4, fondo: 0.6, color: '#e8e8e8', emision: '#551111', solido: false, comportamiento: 'curacion', capa: 'Jugabilidad' }),
  'Enemigo': una({ forma: 'capsula', y: 1, alto: 2, color: '#dd2222', solido: false, comportamiento: 'enemigo', capa: 'Jugabilidad' }),
  'Zona de peligro': una({ y: 0.1, ancho: 3, alto: 0.2, fondo: 3, color: '#ff4400', emision: '#aa2200', solido: false, comportamiento: 'peligro', capa: 'Jugabilidad' }),
  'Trampolín': una({ y: 0.1, ancho: 2, alto: 0.2, fondo: 2, color: '#22ddaa', solido: false, comportamiento: 'trampolin', capa: 'Jugabilidad' }),
  'Acelerador': una({ y: 0.05, ancho: 2, alto: 0.1, fondo: 4, color: '#ffbb22', textura: 'rayas', solido: false, comportamiento: 'acelerador', capa: 'Jugabilidad' }),
  'Portal': una({ forma: 'toro', y: 1.2, ancho: 2, alto: 2, color: '#aa44ff', emision: '#6611cc', solido: false, comportamiento: 'portal', capa: 'Jugabilidad' }),
  'Teletransporte': una({ forma: 'cilindro', y: 0.05, ancho: 1.5, alto: 0.1, fondo: 1.5, color: '#33ccff', emision: '#1166aa', solido: false, comportamiento: 'teletransporte', capa: 'Jugabilidad' }),
  'Punto de control': una({ forma: 'prisma', y: 0.05, alto: 0.1, ancho: 2, fondo: 2, color: '#44aaff', solido: false, comportamiento: 'checkpoint', capa: 'Jugabilidad' }),
  'Puerta': una({ y: 1.5, ancho: 3, alto: 3, fondo: 0.4, color: '#7a4a2a', textura: 'madera', comportamiento: 'puerta', requisito: 3, capa: 'Jugabilidad' }),
  'Cartel informativo': una({ y: 0.75, ancho: 0.3, alto: 1.5, fondo: 0.3, comportamiento: 'mensaje', mensaje: 'Bienvenido', rotulo: { ...c.rotulo(), texto: 'Información' } }),
  'Meta': una({ forma: 'cono', y: 1, alto: 2, color: '#22ff55', emision: '#117722', solido: false, comportamiento: 'meta', capa: 'Jugabilidad' })
};

export const categorias = [
  ['Escena', ['Jugador', 'Cámara', 'Suelo']],
  ['Formas', ['Vacío', 'Cubo', 'Esfera', 'Cilindro', 'Cápsula', 'Cono', 'Pirámide', 'Toro', 'Nudo', 'Prisma', 'Icosaedro', 'Dodecaedro', 'Tubo', 'Cúpula', 'Plano']],
  ['Construcción', ['Cubo físico', 'Pelota', 'Plataforma', 'Muro', 'Escalera', 'Torre de cajas', 'Habitación', 'Plataforma flotante', 'Plataforma móvil']],
  ['Efectos', ['Luz puntual', 'Fuego', 'Fuente de partículas', 'Rótulo', 'Emisor de sonido', 'Generador de bolas']],
  ['Juego', ['Moneda', 'Botiquín', 'Enemigo', 'Zona de peligro', 'Trampolín', 'Acelerador', 'Portal', 'Teletransporte', 'Punto de control', 'Puerta', 'Cartel informativo', 'Meta']]
];
