// Motor de juego de Glados. Lo usan el editor y los juegos exportados.
import * as THREE from 'three';
import { clone as clonarEsqueleto } from 'three/addons/utils/SkeletonUtils.js';
import { BVHLoader } from 'three/addons/loaders/BVHLoader.js';
import { Reflector } from 'three/addons/objects/Reflector.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { SSAOPass } from 'three/addons/postprocessing/SSAOPass.js';
import { BokehPass } from 'three/addons/postprocessing/BokehPass.js';
import { ShaderPass } from 'three/addons/postprocessing/ShaderPass.js';
import { FXAAShader } from 'three/addons/shaders/FXAAShader.js';
import { VignetteShader } from 'three/addons/shaders/VignetteShader.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { SSRPass } from 'three/addons/postprocessing/SSRPass.js';
import { Sky } from 'three/addons/objects/Sky.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { OBJLoader } from 'three/addons/loaders/OBJLoader.js';
import { FBXLoader } from 'three/addons/loaders/FBXLoader.js';
import { STLLoader } from 'three/addons/loaders/STLLoader.js';

export const esImagen = n => /\.(png|jpe?g|gif|webp|svg)$/i.test(n);
export const esModelo = n => /\.(glb|gltf|obj|fbx|stl)$/i.test(n);
export const esAudio = n => /\.(mp3|wav|ogg|m4a)$/i.test(n);

const _geoCache = new Map();
const geo = (nombre, crear) => { if (!_geoCache.has(nombre)) _geoCache.set(nombre, crear()); return _geoCache.get(nombre); };
export const formas = {
  caja: () => geo('caja', () => new THREE.BoxGeometry(1, 1, 1)),
  esfera: () => geo('esfera', () => new THREE.SphereGeometry(0.5, 32, 16)),
  cilindro: () => geo('cilindro', () => new THREE.CylinderGeometry(0.5, 0.5, 1, 32)),
  capsula: () => geo('capsula', () => new THREE.CapsuleGeometry(0.3, 0.4, 8, 16)),
  cono: () => geo('cono', () => new THREE.ConeGeometry(0.5, 1, 32)),
  piramide: () => geo('piramide', () => new THREE.ConeGeometry(0.7, 1, 4)),
  toro: () => geo('toro', () => new THREE.TorusGeometry(0.35, 0.15, 16, 48)),
  nudo: () => geo('nudo', () => new THREE.TorusKnotGeometry(0.3, 0.1, 96, 16)),
  gema: () => geo('gema', () => new THREE.OctahedronGeometry(0.5)),
  icosaedro: () => geo('icosaedro', () => new THREE.IcosahedronGeometry(0.5)),
  dodecaedro: () => geo('dodecaedro', () => new THREE.DodecahedronGeometry(0.5)),
  tetraedro: () => geo('tetraedro', () => new THREE.TetrahedronGeometry(0.6)),
  tubo: () => geo('tubo', () => new THREE.CylinderGeometry(0.5, 0.5, 1, 32, 1, true)),
  prisma: () => geo('prisma', () => new THREE.CylinderGeometry(0.55, 0.55, 1, 6)),
  semiesfera: () => geo('semiesfera', () => new THREE.SphereGeometry(0.5, 32, 16, 0, Math.PI * 2, 0, Math.PI / 2)),
  plano: () => geo('plano', () => new THREE.BoxGeometry(1, 0.02, 1)),
  vacio: () => geo('vacio', () => new THREE.BoxGeometry(0.3, 0.3, 0.3))
};

export const comportamientos = ['ninguno', 'girar', 'flotar', 'moneda', 'enemigo', 'peligro', 'curacion', 'trampolin',
  'acelerador', 'portal', 'teletransporte', 'checkpoint', 'puerta', 'mensaje', 'meta'];
export const texturas = ['ninguna', 'ajedrez', 'ladrillos', 'ruido', 'rayas', 'rejilla', 'puntos', 'madera', 'imagen'];

// Valores por defecto de un objeto. Los proyectos antiguos se completan con estos.
export const porDefecto = () => ({
  tipo: '', nombre: 'Objeto', forma: 'caja', x: 0, y: 0.5, z: 0, ancho: 1, alto: 1, fondo: 1, rot: [0, 0, 0],
  activo: true, estatico: false, bloqueado: false, oculto: false, uid: '', padre: '', capa: 'Default', etiqueta: '',
  dinamico: false, solido: true, gravedad: 1, rebote: 0.3, friccion: 5, masa: 1,
  comportamiento: 'ninguno', velocidad: 2, alcance: 12, dano: 30, fuerza: 13, puntos: 1, destino: '', mensaje: '', requisito: 0,
  color: '#b5793a', emision: '#000000', rugosidad: 0.7, metalico: 0, opacidad: 1, barniz: 0, transmision: 0, ior: 1.5,
  iridiscencia: 0, terciopelo: 0, relieve: 0, brilloEmision: 1, textura: 'ninguna', repetir: 1, texGiro: 0, texX: 0, texY: 0,
  alambre: false, facetado: false, sombra: true, visible: true,
  luz: 0, colorLuz: '#ffddaa', alcanceLuz: 0,
  giroX: 0, giroY: 0, giroZ: 0, vaivenX: 0, vaivenY: 0, vaivenZ: 0, ritmo: 1,
  anims: [], pieza: -1, colision: 'auto', modelo: '', mapa: false, scripts: [], props: {}, interaccion: null,
  particulas: null, audio: null, rotulo: null, generador: null, vidaUtil: 0
});

export const componentesNuevos = {
  particulas: () => ({ cantidad: 80, color: '#ffaa33', tamano: 0.15, vida: 1.5, velocidad: 2, dispersion: 0.6, gravedad: -1 }),
  audio: () => ({ clip: 'moneda', volumen: 0.6, bucle: false, alIniciar: false, alTocar: true }),
  rotulo: () => ({ texto: 'Rótulo', color: '#ffffff', tamano: 1, altura: 1 }),
  generador: () => ({ intervalo: 2, maximo: 10, impulso: 4 })
};

export const fotograma = o => ({ x: o.x, y: o.y, z: o.z, rot: [...o.rot], ancho: o.ancho, alto: o.alto, fondo: o.fondo, color: o.color, opacidad: o.opacidad, luz: o.luz });
const suavizados = { lineal: k => k, suave: k => k * k * (3 - 2 * k), entrar: k => k * k, salir: k => k * (2 - k), salto: k => k < 1 ? 0 : 1,
  rebote: k => { const n = 7.5625, d = 2.75; return k < 1 / d ? n * k * k : k < 2 / d ? n * (k -= 1.5 / d) * k + 0.75 : k < 2.5 / d ? n * (k -= 2.25 / d) * k + 0.9375 : n * (k -= 2.625 / d) * k + 0.984375; },
  elastico: k => k === 0 || k === 1 ? k : 2 ** (-10 * k) * Math.sin((k * 10 - 0.75) * 2.0944) + 1 };
// Estado de un clip en el segundo t
export function muestrear(clip, t) {
  const c = clip.claves;
  if (!c.length) return null;
  let lo = 0, hi = c.length - 1, i = -1;
  while (lo <= hi) {
    const mid = (lo + hi) >> 1;
    if (c[mid].t >= t) { i = mid; hi = mid - 1; } else lo = mid + 1;
  }
  if (i <= 0) return i === 0 ? c[0] : c.at(-1);
  const a = c[i - 1], b = c[i], f = (suavizados[a.suave] ?? suavizados.suave)((t - a.t) / (b.t - a.t || 1));
  const m = (x, y) => x + (y - x) * f;
  const v = Object.fromEntries(['x', 'y', 'z', 'ancho', 'alto', 'fondo', 'opacidad', 'luz'].map(k => [k, m(a[k], b[k])]));
  v.rot = a.rot.map((x, j) => m(x, b.rot[j]));
  v.color = '#' + new THREE.Color(a.color).lerp(new THREE.Color(b.color), Math.min(1, Math.max(0, f))).getHexString();
  return v;
}

// Port WebGL 2 de AMD FidelityFX FSR 1 (ffx_fsr1.h, EASU y RCAS).
// Copyright (c) 2021 Advanced Micro Devices, Inc. All rights reserved.
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
function crearFSR() {
  const paso = fragmentShader => new ShaderPass({
    uniforms:{ tDiffuse:{value:null}, fuerza:{value:0.6} },
    vertexShader:'varying vec2 vUv; void main(){vUv=uv; gl_Position=vec4(position.xy,0.,1.);}',
    fragmentShader:`uniform sampler2D tDiffuse; uniform float fuerza; varying vec2 vUv;
      vec3 leer(ivec2 p){return texelFetch(tDiffuse,clamp(p,ivec2(0),textureSize(tDiffuse,0)-1),0).rgb;}
      ${fragmentShader}`
  });
  const easu=paso(`
    const ivec2 off[12]=ivec2[12](ivec2(0,-1),ivec2(1,-1),ivec2(-1,0),ivec2(0),ivec2(1,0),ivec2(2,0),
      ivec2(-1,1),ivec2(0,1),ivec2(1,1),ivec2(2,1),ivec2(0,2),ivec2(1,2));
    void main(){
      vec2 p=vUv*vec2(textureSize(tDiffuse,0))-.5, f=fract(p);
      vec3 c[12]; float l[12];
      for(int i=0;i<12;i++){ c[i]=leer(ivec2(floor(p))+off[i]); l[i]=dot(c[i],vec3(.5,1.,.5)); }
      vec2 dir=vec2(0.); float len=0.;
      for(int i=0;i<4;i++){
        int j=3+i%2+4*(i/2);
        vec2 a=vec2(l[j-1],l[i<2?i:j-4]), b=vec2(l[j+1],l[i<2?j+4:i+8]);
        float w=(i%2==0?1.-f.x:f.x)*(i<2?1.-f.y:f.y);
        dir+=(b-a)*w;
        vec2 r=min(vec2(1.),abs(b-a)/max(vec2(1e-6),max(abs(b-l[j]),abs(l[j]-a))));
        len+=dot(r,r)*w;
      }
      dir=dot(dir,dir)<1./32768.?vec2(1.,0.):normalize(dir);
      len*=len*.25;
      vec2 scale=mix(vec2(1.),vec2(1./max(abs(dir.x),abs(dir.y)),.5),len);
      float lob=.5-.29*len, total=0.; vec3 sum=vec3(0.);
      for(int i=0;i<12;i++){
        vec2 d=vec2(off[i])-f;
        vec2 v=vec2(dot(d,dir),dot(d,vec2(-dir.y,dir.x)))*scale;
        float r=min(dot(v,v),1./lob), b=.4*r-1., a=lob*r-1.;
        float w=(1.5625*b*b-.5625)*a*a;
        sum+=w*c[i]; total+=w;
      }
      vec3 lo=min(min(c[3],c[4]),min(c[7],c[8])), hi=max(max(c[3],c[4]),max(c[7],c[8]));
      gl_FragColor=vec4(clamp(sum/max(total,1e-6),lo,hi),1.);
    }`);
  const rcas=paso(`
    void main(){
      ivec2 p=ivec2(gl_FragCoord.xy),x=ivec2(1,0),y=ivec2(0,1);
      vec3 a=leer(p-x),b=leer(p+x),c=leer(p-y),d=leer(p+y),e=leer(p);
      vec3 lo=min(min(a,b),min(c,d)),hi=max(max(a,b),max(c,d));
      vec3 l=max(-min(lo,e)/max(4.*hi,vec3(1e-6)),(1.-max(hi,e))/min(4.*lo-4.,vec3(-1e-6)));
      float w=clamp(max(l.x,max(l.y,l.z)),-.1875,0.)*fuerza;
      gl_FragColor=vec4((e+w*(a+b+c+d))/(1.+4.*w),1.);
    }`);
  const intermedio=new THREE.WebGLRenderTarget(1,1,{depthBuffer:false});
  rcas.renderToScreen=true;
  return (renderer,entrada,nitidez)=>{
    intermedio.setSize(renderer.domElement.width,renderer.domElement.height);
    easu.render(renderer,intermedio,entrada);
    rcas.uniforms.fuerza.value=nitidez;
    rcas.render(renderer,null,intermedio);
  };
}
export const escaladores = {'Manual':1,'FSR 1 · Ultra calidad':1/1.3,'FSR 1 · Calidad':1/1.5,'FSR 1 · Equilibrado':1/1.7,'FSR 1 · Rendimiento':0.5};
export const accionesBase = () => ({
  avanzar:['KeyW',12], retroceder:['KeyS',13], izquierda:['KeyA',14], derecha:['KeyD',15],
  saltar:['Space',0], correr:['ShiftLeft',1], usar:['KeyE',2], disparar:['KeyQ',7], empujar:['KeyG',3]
});
export const ajustesPorDefecto = () => ({
  entrada: { acciones: accionesBase(), zona: 0.18, indice: -1, flechas: true },
  mundo: { radio: 0.35, altoCuerpo: 2, escalon: 0.45, gravedad: -20, salto: 7, escalaTiempo: 1, caidaLimite: -20, pasosMax: 5, friccionAire: 0.02, vientoX: 0, vientoZ: 0, subPasos: 1,
    unidades: 'metros', velocidadMaxima: 100, dormirFisicas: true, distanciaFisicas: 250 },
  vista: { fondo: '#15131f', niebla: 0, nieblaColor: '#1a1630', nieblaLineal: false, nieblaCerca: 10, nieblaLejos: 120, sombras: true, exposicion: 1, resolucion: 1, near: 0.1, far: 1000 },
  reflejos: { espejo: false, entorno: 0.4, reflejoSuelo: 0.35, ssr: false, ssrFuerza: 0.45, ssrMaxDist: 30, ssrGrosor: 0.1, ssrDesenfoque: true },
  raytracing: { habilitado: true, backend: 'Vulkan KHR', sombras: true, reflejos: true, iluminacionGlobal: false,
    escalador:'Nativa',
    muestras: 1, rebotes: 1, distancia: 80, denoiser: true, historial: 16, alphaTemporal: 0.0625,
    clamp: 10, escalaResolucion: 1, actualizarTLAS: 'dinamico', presupuestoVRAM: 4600, previewSSR: false },
  efectos: { bloom: false, fuerza: 0.6, hora: 14, cicloDia: false, velocidadDia: 0.5,
    ssao: false, ssaoRadio: 4, ssaoIntensidad: 1.2,
    dof: false, dofFoco: 18, dofApertura: 0.00008, dofMax: 0.01,
    fxaa: true, vineta: true, vinetaOscuridad: 1.1, vinetaOffset: 0.1,
    grano: 0, aberracion: 0, brilloImg: 0, contraste: 1, saturacion: 1,
    nitidez: 0, scanlines: 0, posterizar: 0, tinte: '#ffffff', tinteFuerza: 0 },
  jugador: { altura: 1.2, alturaMira: 0.9, hombro: 0, primera: false, vida: 100, andar: 3.5, correr: 7, distancia: 6, escala: 1,
    camisa: '#7c5cff', pantalon: '#232136', piel: '#f1c27d', inicioX: 0, inicioY: 0, inicioZ: 0, visible: true, disparo: true, empuje: true,
    sensibilidad: 0.005, invertirY: false, zoomMin: 2, zoomMax: 30, fovPrimera: 80, bob: 1, inercia: 0.1, alturaOjos: 1.75, velocidadAgachado: 1.8 },
  graficos: { tono: 'ACES', colorSol: '#ffdca8', ambiente: 0.55, colorAmbiente: '#9ea7ff', suelo: '#4d6a58', tamanoSuelo: 60, rejilla: true, sombraSuave: 2,
    umbral: 0.85, radio: 0.4, sueloImg: '', cieloImg: '', verSuelo: true,
    sombraTam: 2048, sombraTipo: 'suave', anisotropia: 8, dprMax: 2,
    sesgoNormal: 0.025, sesgo: -0.00015, radioSombras: 40,
    escalador:'Manual', nitidezFSR:0.6,
    cieloProcedural: false, turbidez: 8, rayleigh: 2, mie: 0.005, mieDir: 0.8,
    rejillaColor: '#7d7396', rejillaOpacidad: 0.45, filtroTextura: 'anisotropico', mipmaps: true,
    compresionTexturas: false, resolucionTextura: 2048, reflectionProbes: true, probeResolucion: 256,
    probeActualizacion: 0.25, occlusionDistancia: true, cascadas: 3, contactShadows: true, contactShadowFuerza: 0.7 },
  audio: { maestro: 1, musica: 0.8, efectos: 1, silencio: false, espacial: true, distanciaMaxima: 80, rolloff: 1, doppler: true, vocesMaximas: 32, latenciaBaja: false },
  depuracion: { mostrarFps: false, mostrarFisicas: false, mostrarLuces: false, mostrarEjes: true, pausaAlPerderFoco: false },
  rendimiento: { modoCalidad: 'Alto', limitarFps: false, fpsObjetivo: 60, pausaSegundoPlano: true,
    preCargarModelos: true, sombrasDinamicas: true, distanciaDibujado: 500,
    cullingDistancia: true, streamingSectores: true, tamanoSector: 64, sectoresCarga: 2,
    objetosMaximos: 12000, instancing: true, agruparGeometria: true, liberarAssets: true,
    calidadAdaptativa: false, fpsMinimo: 30, resolucionMinima: 0.6, fisicasDistancia: 250,
    sombrasDistancia: 150, reflejosDistancia: 80, precargaRadio: 160 },
  interfaz: { escalaUi: 100, densidad: 'comoda', animacionesUi: true, mostrarConsejos: true, confirmarBorrado: true, idioma: 'es', contraste: 'normal', escalaTexto: 100, interfazSegura: true },
  jugabilidad: { dificultad: 'Normal', vidas: 3, reintentos: true, autoguardado: true, tiempoLimite: 0, mostrarHud: true, mostrarPuntero: true,
    checkpoints: true, guardadoManual: true, danoCaida: true, multiplicadorDano: 1, camaraSuave: true, vibracion: true },
  sol: 2, fov: 75
});

export const tonos = { ACES: THREE.ACESFilmicToneMapping, AgX: THREE.AgXToneMapping, Neutro: THREE.NeutralToneMapping,
  Cine: THREE.CineonToneMapping, Ninguno: THREE.NoToneMapping };

const nuevoUid = () => Math.random().toString(36).slice(2, 10);
const copiar = v => JSON.parse(JSON.stringify(v));

const cacheTexturas = new Map();
function dibujarTextura(tipo) {
  if (cacheTexturas.has(tipo)) return cacheTexturas.get(tipo);
  const lienzo = document.createElement('canvas');
  lienzo.width = lienzo.height = 128;
  const g = lienzo.getContext('2d');
  g.fillStyle = '#fff'; g.fillRect(0, 0, 128, 128);
  g.fillStyle = '#777';
  if (tipo === 'ajedrez') { g.fillRect(0, 0, 64, 64); g.fillRect(64, 64, 64, 64); }
  if (tipo === 'ladrillos') for (let f = 0; f < 4; f++) {
    g.fillRect(0, f * 32, 128, 4);
    for (let x = (f % 2) * 32; x < 128; x += 64) g.fillRect(x, f * 32, 4, 32);
  }
  if (tipo === 'ruido') for (let i = 0; i < 2000; i++) g.fillRect(Math.random() * 128, Math.random() * 128, 3, 3);
  if (tipo === 'rayas') for (let x = 0; x < 128; x += 32) g.fillRect(x, 0, 16, 128);
  if (tipo === 'rejilla') for (let x = 0; x < 128; x += 32) { g.fillRect(x, 0, 3, 128); g.fillRect(0, x, 128, 3); }
  if (tipo === 'puntos') for (let x = 16; x < 128; x += 32) for (let y = 16; y < 128; y += 32) { g.beginPath(); g.arc(x, y, 8, 0, 7); g.fill(); }
  if (tipo === 'madera') for (let y = 0; y < 128; y += 6) { g.globalAlpha = 0.2 + Math.random() * 0.6; g.fillRect(0, y, 128, 2 + Math.random() * 3); }
  const t = new THREE.CanvasTexture(lienzo);
  t.colorSpace = THREE.SRGBColorSpace;
  cacheTexturas.set(tipo, t);
  return t;
}

// El límite regula la entrega de imágenes; la simulación usa tiempo transcurrido.
export function crearReloj() {
  let anterior, proximo, limite;
  return (ahora, cfg, suspendido = false) => {
    const fps = cfg.limitarFps ? Math.max(15, Math.min(240, +cfg.fpsObjetivo || 60)) : 0;
    if (suspendido) { anterior = undefined; return null; }
    if (anterior === undefined || limite !== fps) {
      anterior = proximo = ahora;
      limite = fps;
    }
    if (ahora + 0.1 < proximo) return null;
    const dt = Math.max(0, ahora - anterior) / 1000;
    anterior = ahora;
    const periodo = 1000 / fps;
    proximo = fps ? (ahora - proximo >= periodo ? ahora : proximo) + periodo : ahora;
    return dt;
  };
}

export function perfilGrafico(a, nivel) {
  const i = ['Bajo','Medio','Alto','Ultra'].indexOf(nivel);
  if (i < 0) return;
  a.rendimiento.modoCalidad = nivel;
  a.vista.resolucion = [0.7,0.85,1,1][i];
  a.vista.sombras = i > 0;
  Object.assign(a.graficos, { anisotropia: [1,4,8,16][i], filtroTextura: i ? 'anisotropico' : 'bilinear', mipmaps: true });
  Object.assign(a.graficos, { sombraTam: [512,1024,2048,4096][i], dprMax: [1,1,1.5,2][i], sombraTipo: i < 2 ? 'pcf' : 'suave' });
  Object.assign(a.efectos, { bloom: i >= 2, fuerza: 0.25, ssao: i === 3, dof: false, fxaa: true });
  Object.assign(a.reflejos, { espejo: false, ssr: i === 3 });
  a.raytracing.previewSSR = false;
}

export async function crearMotor(contenedor) {
  const bytes = Uint8Array.from(atob(window.FISICAS_WASM), c => c.charCodeAt(0));
  const fisicas = (await WebAssembly.instantiate(bytes)).instance.exports;

  const escena = new THREE.Scene();
  const fondo = new THREE.Color('#202030');
  escena.background = fondo;
  escena.fog = new THREE.FogExp2(0x202030, 0);
  const renderer = new THREE.WebGLRenderer({ antialias: true, preserveDrawingBuffer: true, powerPreference: 'high-performance' });
  renderer.shadowMap.enabled = true;
  renderer.info.autoReset = false;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  contenedor.appendChild(renderer.domElement);
  const camara = new THREE.PerspectiveCamera(75, 1, 0.1, 1000);
  camara.position.set(0, 4, 8);
  const generador = new THREE.PMREMGenerator(renderer), sala = new RoomEnvironment();
  escena.environment = generador.fromScene(sala).texture;
  sala.dispose(); generador.dispose();

  const cielo = new Sky();
  cielo.scale.setScalar(100);
  cielo.frustumCulled = false;
  cielo.visible = false;
  escena.add(cielo);

  const sol = new THREE.DirectionalLight(0xffffff, 2);
  sol.position.set(15, 30, 12);
  sol.castShadow = true;
  Object.assign(sol.shadow.camera, { left: -40, right: 40, top: 40, bottom: -40, far: 120 });
  sol.shadow.mapSize.set(2048, 2048);
  const ambiente = new THREE.AmbientLight(0xffffff, 0.5);
  const suelo = new THREE.Mesh(new THREE.PlaneGeometry(1, 1), new THREE.MeshStandardMaterial({ color: 0x3a6b45 }));
  suelo.rotation.x = -Math.PI / 2;
  suelo.receiveShadow = true;
  const rejilla = new THREE.GridHelper(1, 60, 0x555555, 0x555555);
  const espejo = new Reflector(new THREE.PlaneGeometry(1, 1), { textureWidth: 512, textureHeight: 512, color: 0x889099 });
  espejo.rotation.x = -Math.PI / 2;
  espejo.position.y = 0.01;
  espejo.visible = false;
  const focoSolar = new THREE.Group();
  focoSolar.add(sol, sol.target);
  escena.add(focoSolar, ambiente, suelo, rejilla, espejo);

  // Personaje
  const caja = (w, h, d, color) => new THREE.Mesh(new THREE.BoxGeometry(w, h, d), new THREE.MeshStandardMaterial({ color }));
  const personaje = new THREE.Group();
  const torso = caja(0.7, 0.8, 0.4, 0x3366dd); torso.position.y = 1.15;
  const cabeza = caja(0.45, 0.45, 0.45, 0xf1c27d); cabeza.position.y = 1.8;
  const nariz = caja(0.1, 0.1, 0.1, 0xc98c5a); nariz.position.set(0, 1.78, 0.27);
  personaje.add(torso, cabeza, nariz);
  const extremidad = (x, y, color) => {
    const pivote = new THREE.Group();
    pivote.position.set(x, y, 0);
    const malla = caja(0.22, 0.75, 0.25, color);
    malla.position.y = -0.375;
    pivote.add(malla);
    personaje.add(pivote);
    return pivote;
  };
  const piernaI = extremidad(-0.18, 0.75, 0x222233), piernaD = extremidad(0.18, 0.75, 0x222233);
  const brazoI = extremidad(-0.47, 1.5, 0xf1c27d), brazoD = extremidad(0.47, 1.5, 0xf1c27d);
  personaje.traverse(m => { if (m.isMesh) m.castShadow = true; });
  escena.add(personaje);

  const composer = new EffectComposer(renderer);
  const pasoRender = new RenderPass(escena, camara);
  const brillo = new UnrealBloomPass(new THREE.Vector2(256, 256), 0.6, 0.4, 0.85);
  const ssao = new SSAOPass(escena, camara, 512, 512);
  ssao.kernelRadius = 4;
  ssao.minDistance = 0.005; ssao.maxDistance = 0.1;
  const dof = new BokehPass(escena, camara, { focus: 18, aperture: 0.00008, maxblur: 0.01, width: 512, height: 512 });
  const fxaa = new ShaderPass(FXAAShader);
  const vineta = new ShaderPass(VignetteShader);
  vineta.uniforms.offset.value = 0.95; vineta.uniforms.darkness.value = 1.1;
  const granoPass = new ShaderPass({
    uniforms: { tDiffuse: { value: null }, cantidad: { value: 0 }, tiempo: { value: 0 } },
    vertexShader: 'varying vec2 vUv; void main(){ vUv=uv; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.0); }',
    fragmentShader: 'uniform sampler2D tDiffuse; uniform float cantidad; uniform float tiempo; varying vec2 vUv; float rnd(vec2 co){ return fract(sin(dot(co.xy, vec2(12.9898,78.233))+tiempo)*43758.5453); } void main(){ vec4 c=texture2D(tDiffuse,vUv); float g=(rnd(vUv)-0.5)*cantidad; gl_FragColor=vec4(c.rgb+g, c.a); }'
  });
  const aberracionPass = new ShaderPass({
    uniforms: { tDiffuse: { value: null }, cantidad: { value: 0 } },
    vertexShader: 'varying vec2 vUv; void main(){ vUv=uv; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.0); }',
    fragmentShader: 'uniform sampler2D tDiffuse; uniform float cantidad; varying vec2 vUv; void main(){ vec2 d = (vUv - 0.5) * cantidad; gl_FragColor = vec4(texture2D(tDiffuse, vUv + d).r, texture2D(tDiffuse, vUv).g, texture2D(tDiffuse, vUv - d).b, 1.0); }'
  });
  const colorPass = new ShaderPass({
    uniforms: { tDiffuse: { value: null }, brillo: { value: 0 }, contraste: { value: 1 }, saturacion: { value: 1 }, tinte: { value: new THREE.Color('#ffffff') }, tinteFuerza: { value: 0 }, posterizar: { value: 0 }, scanlines: { value: 0 }, tiempo: { value: 0 }, nitidez:{value:0}, texel:{value:new THREE.Vector2(1,1)} },
    vertexShader: 'varying vec2 vUv; void main(){ vUv=uv; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.0); }',
    fragmentShader: `uniform sampler2D tDiffuse; uniform float brillo; uniform float contraste; uniform float saturacion; uniform vec3 tinte; uniform float tinteFuerza; uniform float posterizar; uniform float scanlines; uniform float tiempo; uniform float nitidez; uniform vec2 texel; varying vec2 vUv;
      void main(){ vec4 c = texture2D(tDiffuse, vUv); vec3 rgb = c.rgb;
      if (nitidez > 0.0) { vec3 blur = (texture2D(tDiffuse, vUv + vec2(texel.x,0.0)).rgb + texture2D(tDiffuse, vUv - vec2(texel.x,0.0)).rgb + texture2D(tDiffuse, vUv + vec2(0.0,texel.y)).rgb + texture2D(tDiffuse, vUv - vec2(0.0,texel.y)).rgb) * 0.25; rgb = rgb + (rgb - blur) * nitidez; }
      rgb = rgb + brillo; rgb = (rgb - 0.5) * contraste + 0.5; float l = dot(rgb, vec3(0.2126,0.7152,0.0722)); rgb = mix(vec3(l), rgb, saturacion);
      if (posterizar > 1.0) { float p = floor(posterizar); rgb = floor(rgb * p) / p; }
      rgb = mix(rgb, rgb * tinte, clamp(tinteFuerza,0.0,1.0));
      if (scanlines > 0.0) { float s = sin((vUv.y + tiempo*0.02) * 800.0) * 0.5 + 0.5; rgb *= 1.0 - s * scanlines * 0.25; }
      gl_FragColor = vec4(max(rgb,vec3(0.0)), c.a); }`
  });
  const ssr = new SSRPass({ renderer, scene: escena, camera: camara, width: innerWidth || 1, height: innerHeight || 1, groundReflector: null, selects: null });
  ssr.opacity = 0.35; ssr.maxDistance = 20; ssr.thickness = 0.1; ssr.infiniteThick = false; ssr.bouncing = false; ssr.blur = true;
  // SSRPass genera su propio pase de color. Evitar dibujar la escena dos veces.
  for (const pass of [pasoRender, ssr, ssao, dof, brillo, aberracionPass, colorPass, fxaa, vineta, granoPass, new OutputPass()]) composer.addPass(pass);
  ssao.enabled = false; dof.enabled = false; brillo.enabled = false; vineta.enabled = true; granoPass.enabled = false; fxaa.enabled = true; aberracionPass.enabled = false; colorPass.enabled = false; ssr.enabled = false;

  const objetos = [];
  const presentes = new Set();
  const ajustes = ajustesPorDefecto();
  const teclas = new Set();
  const pulsadas = new Set(), soltadas = new Set(), botones = new Set();
  const dispositivo = () => {
    const pads = navigator.getGamepads?.() ?? [];
    const i = ajustes.entrada.indice;
    return i < 0 ? Array.from(pads).find(Boolean) : pads[i];
  };
  function eje(i) {
    const v = dispositivo()?.axes[i] || 0, zona = ajustes.entrada.zona;
    return Math.sign(v) * Math.max(0, Math.abs(v)-zona) / (1-zona);
  }
  const vinculo = (nombre,o) => o?.acciones?.[nombre] ?? ajustes.entrada.acciones[nombre] ?? [];
  function activa(nombre,o) {
    const [k,b] = vinculo(nombre,o);
    return teclas.has(k) || botones.has(b);
  }
  function evento(lista,nombre,o) {
    const [k,b] = vinculo(nombre,o);
    return lista.has(k) || lista.has(b);
  }
  function limpiarEntrada() { teclas.clear(); pulsadas.clear(); soltadas.clear(); }
  function leerMando() {
    const pad = dispositivo();
    for (let i=0; i<32; i++) {
      const actual = !!pad?.buttons[i]?.pressed;
      if (botones.has(i) === actual) continue;
      if (actual) botones.add(i); else botones.delete(i);
      if (actual && motor.alBoton?.(i)) continue;
      if (pausado) continue;
      (actual ? pulsadas : soltadas).add(i);
      if (actual) ejecutarEntrada(i);
    }
  }
  let archivos = {};
  let jugando = false, pausado = false, copia = null, estado = {}, tiempo = 0, paso = 0;
  let porObjeto = [], globales = [], cronometros = new Map();
  let giro = 0, inclinacion = 0.35, sonando = [], audioCtx = null;

  const motor = {
    contiene: o=>presentes.has(o),
    THREE, escena, renderer, camara, sol, suelo, rejilla, personaje, objetos, ajustes, teclas, fisicas, fondo,
    registrar: (tipo, texto) => (tipo === 'error' ? console.error : console.log)(texto),
    alEstado: () => {}, alCrearse: () => {}, alModelo: () => {}, alCarga: () => {}, alInteraccion: () => {},
    listo: () => cadena, get cargando() { return pendientes > 0; },
    get archivos() { return archivos; }, set archivos(a) { archivos = a; },
    get jugando() { return jugando; }, get pausado() { return pausado; }, set pausado(v) {
      if (pausado === v) return;
      pausado = v; limpiarEntrada();
      for (const a of sonando) {
        if (v) { a.reanudar = !a.paused; a.pause(); }
        else if (a.reanudar) a.play().catch(() => {});
      }
      if (audioCtx) (v ? audioCtx.suspend() : audioCtx.resume()).catch(() => {});
      motor.alPausar?.(v);
    },
    get estado() { return estado; }, get tiempo() { return tiempo; }
  };

  // Audio: sonidos sintetizados y archivos del proyecto
  const presets = { moneda: [880, 1320, 0.12], salto: [300, 600, 0.15], golpe: [160, 60, 0.18], laser: [1200, 200, 0.2],
    portal: [200, 900, 0.5], victoria: [523, 1046, 0.6], alarma: [700, 500, 0.4] };
  motor.sonidos = Object.keys(presets);
  function sonar(clip, volumen = 0.5, bucle = false) {
    const cfg = ajustes.audio ?? { maestro: 1, efectos: 1, silencio: false };
    const silencio = motor.silencio || !!cfg.silencio;
    const vol = Math.min(1, volumen * (cfg.maestro ?? 1) * (cfg.efectos ?? 1));
    if (archivos[clip]) {
      const a = new Audio(archivos[clip]);
      a.volumenBase = volumen;
      a.volume = Math.min(1, volumen * cfg.maestro * (bucle ? cfg.musica : cfg.efectos)); a.loop = bucle; a.muted = silencio;
      a.onended = () => { const i = sonando.indexOf(a); if (i >= 0) sonando.splice(i, 1); };
      a.play().catch(() => {});
      sonando.push(a);
      return;
    }
    const p = presets[clip];
    if (!p || silencio || vol <= 0) return;
    audioCtx ??= new AudioContext();
    const o = audioCtx.createOscillator(), g = audioCtx.createGain(), t = audioCtx.currentTime;
    o.type = 'square';
    o.frequency.setValueAtTime(p[0], t);
    o.frequency.exponentialRampToValueAtTime(p[1], t + p[2]);
    g.gain.setValueAtTime(vol * 0.2, t);
    g.gain.exponentialRampToValueAtTime(0.001, t + p[2]);
    o.connect(g).connect(audioCtx.destination);
    o.start(t); o.stop(t + p[2]);
  }
  function pararSonidos() { sonando.forEach(a => a.pause()); sonando = []; }
  motor.sonar = sonar;
  motor.silencio = false;

  // Partículas y rótulos
  function quitarHijo(o, clave) {
    const h = o.malla.userData[clave];
    if (!h) return;
    h.removeFromParent();
    h.geometry?.dispose();
    if (clave === 'rotulo') h.material.map?.dispose();
    h.material.dispose();
    delete o.malla.userData[clave];
  }
  function montarParticulas(o) {
    quitarHijo(o, 'particulas');
    const p = o.particulas;
    if (!p) return;
    const n = Math.max(1, Math.min(2000, Math.round(p.cantidad)));
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
    const puntos = new THREE.Points(g, new THREE.PointsMaterial({ color: p.color, size: p.tamano, transparent: true, opacity: 0.9, depthWrite: false }));
    puntos.frustumCulled = false;
    puntos.userData.semillas = Array.from({ length: n }, () => [Math.random() - 0.5, Math.random(), Math.random() - 0.5, Math.random()]);
    escena.add(puntos);
    o.malla.userData.particulas = puntos;
  }
  function moverParticulas(o, reloj) {
    const puntos = o.malla.userData.particulas;
    if (!puntos) return;
    puntos.visible = o.activo;
    if (!o.activo) return;
    const p = o.particulas, pos = puntos.geometry.attributes.position, arr = pos.array, semillas = puntos.userData.semillas;
    puntos.position.copy(o.malla.position);
    for (let i = 0; i < semillas.length; i++) {
      const [a, b, c, d] = semillas[i];
      const t = (reloj / p.vida + d) % 1 * p.vida;
      const k = a * p.dispersion * p.velocidad * t * 2, h = (0.3 + b * 0.7) * p.velocidad * t + p.gravedad * t * t / 2, j = c * p.dispersion * p.velocidad * t * 2;
      arr[i * 3] = k; arr[i * 3 + 1] = h; arr[i * 3 + 2] = j;
    }
    pos.needsUpdate = true;
  }
  function montarRotulo(o) {
    quitarHijo(o, 'rotulo');
    const r = o.rotulo;
    if (!r) return;
    const c = document.createElement('canvas');
    c.width = 512; c.height = 128;
    const g = c.getContext('2d');
    g.font = 'bold 56px sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle';
    g.lineWidth = 8; g.strokeStyle = '#000'; g.strokeText(r.texto, 256, 64, 500);
    g.fillStyle = r.color; g.fillText(r.texto, 256, 64, 500);
    const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: new THREE.CanvasTexture(c) }));
    s.material.map.colorSpace = THREE.SRGBColorSpace;
    escena.add(s);
    o.malla.userData.rotulo = s;
  }
  function moverRotulo(o) {
    const s = o.malla.userData.rotulo;
    if (!s) return;
    s.visible = o.activo;
    s.position.copy(o.malla.position).y += o.alto / 2 + o.rotulo.altura / 2;
    s.scale.set(4 * o.rotulo.tamano, o.rotulo.tamano, 1);
  }

  // Mapas de colisión a partir de las mallas de un modelo
  function soltarCajas(o) {
    (o.malla.userData.cajas ?? []).forEach(i => fisicas.quitar(i));
    o.malla.userData.cajas = [];
  }
  // Colisión exacta: los triángulos de la malla, en coordenadas del mundo
  const exacta = o => !o.dinamico && o.forma !== 'vacio' && (o.mapa || o.colision === 'malla' ||
    (o.colision === 'auto' && (!!o.modelo || o.forma !== 'caja' || o.rot.some(Boolean))));

  // Reutiliza materiales/texturas iguales entre piezas del mismo modelo para ahorrar memoria y draw calls
  const _matCache = new Map();
  function materialCompartido(mat) {
    if (!mat) return mat;
    const maps = ['map','normalMap','roughnessMap','metalnessMap','aoMap','emissiveMap','bumpMap','displacementMap','alphaMap'];
    const key = [mat.type, mat.color?.getHex?.(), mat.roughness, mat.metalness, mat.opacity, mat.transparent,
      mat.side, mat.wireframe, mat.emissive?.getHex?.(), mat.emissiveIntensity, mat.name,
      ...maps.map(k => { const t = mat[k]; return t ? [t.image?.src || t.image?.data?.byteLength || t.uuid, t.repeat?.x, t.repeat?.y, t.offset?.x, t.offset?.y, t.rotation, t.wrapS, t.wrapT, t.colorSpace].join(':') : ''; })
    ].join('|');
    if (_matCache.has(key)) { const m = _matCache.get(key); if (m.userData._compartido) return m; }
    mat.userData._compartido = true;
    mat.userData._key = key;
    _matCache.set(key, mat);
    return mat;
  }
  function compartirMateriales(raiz) {
    raiz.traverse(h => {
      if (!h.isMesh) return;
      if (Array.isArray(h.material)) h.material = h.material.map(materialCompartido);
      else h.material = materialCompartido(h.material);
    });
  }
  function materialPropio(mat) {
    if (!mat?.userData?._compartido) return mat;
    const m = mat.clone();
    m.userData = { ...mat.userData, _compartido: false, _base: mat.userData._base ? { ...mat.userData._base } : undefined };
    return m;
  }
  function cajasMapa(o) {
    if (motor.arrastrando) return;   // se recalcula al soltar el gizmo
    const activa = exacta(o) && o.activo && o.solido;
    const clave = activa ? huella(o) + o.malla.children.length : '';
    if (o.malla.userData.claveCol === clave) return;
    o.malla.userData.claveCol = clave;
    soltarCajas(o);
    if (!activa) return;
    o.malla.updateMatrixWorld(true);
    const mallas = [], p = new THREE.Vector3();
    o.malla.traverse(h => { if (h.isMesh && !(h === o.malla && o.modelo)) mallas.push(h); });
    const datos = new Float32Array(mallas.reduce((s, h) => s + (h.geometry.index ?? h.geometry.attributes.position).count * 3, 0));
    let n = 0;
    for (const h of mallas) {
      const pos = h.geometry.attributes.position, ind = h.geometry.index;
      for (let i = 0; i < (ind ?? pos).count; i++) {
        p.fromBufferAttribute(pos, ind ? ind.getX(i) : i).applyMatrix4(h.matrixWorld);
        datos[n++] = p.x; datos[n++] = p.y; datos[n++] = p.z;
      }
    }
    if (!datos.length) return;
    const total = datos.length / 9, lim = new THREE.Box3().setFromArray(datos), tam = lim.getSize(new THREE.Vector3());
    const relleno = Math.ceil(total / 64) * 64;
    const id = fisicas.crear();
    if (id < 0) return;
    fisicas.config(id, 0, 0, 0, 0, 0, 0, false, true, 0, 0, 0, 1);
    const ptr = fisicas.mallaIni(id, relleno);
    if (!ptr) { fisicas.quitar(id); return motor.registrar('aviso', 'Demasiados triángulos: simplifica ' + o.nombre + ' en Blender (Decimate)'); }
    const ordenados=new Float32Array(fisicas.memory.buffer,ptr,relleno*9);
    // Orden Morton de 15 bits. Contar y escribir directamente en WASM evita la copia completa.
    const codigos = new Uint16Array(total), cuentas = new Uint32Array(total>64?32768:1);
    const sx=32/(tam.x||1), sy=32/(tam.y||1), sz=32/(tam.z||1);
    const celda=(i,min,escala)=>Math.min(31,Math.max(0,Math.floor(((datos[i]+datos[i+3]+datos[i+6])/3-min)*escala)));
    const expandir=v=>(v&1)|((v&2)<<2)|((v&4)<<4)|((v&8)<<6)|((v&16)<<8);
    for (let t = 0; t < total; t++) {
      const i=t*9;
      const codigo=total<=64?0:(expandir(celda(i,lim.min.x,sx))<<2)|(expandir(celda(i+1,lim.min.y,sy))<<1)|expandir(celda(i+2,lim.min.z,sz));
      codigos[t]=codigo; cuentas[codigo]++;
    }
    for(let i=0,base=0;i<cuentas.length;i++){ const n=cuentas[i]; cuentas[i]=base; base+=n; }
    for(let t=0;t<total;t++) {
      const d=9*cuentas[codigos[t]]++;
      for(let k=0;k<9;k++) ordenados[d+k]=datos[t*9+k];
    }
    for(let t=total;t<relleno;t++) ordenados.copyWithin(t*9,(total-1)*9,total*9);
    fisicas.mallaFin(id);
    o.malla.userData.cajas.push(id);
  }

  function aplicarFisica(o) {
    if (esFijo(o)) {
      const j = ajustes.jugador;
      if (o.listo && !jugando) {
        if (o.tipo === 'jugador') { Object.assign(j, { inicioX: o.x, inicioY: o.y - 1, inicioZ: o.z }); colocarEnInicio(); }
        else {
          j.distancia = Math.max(2, (o.z - j.inicioZ) / Math.cos(0.35));
          j.altura = o.y - j.inicioY - Math.sin(0.35) * j.distancia;
          j.hombro = o.x - j.inicioX;
        }
      }
      fisicas.config(o.id, o.x, o.y, o.z, o.ancho, o.alto, o.fondo, false, false, 0, 0, 0, 1);
      colocarMarcadores();
      o.huella = huella(o);
      return;
    }
    fisicas.config(o.id, o.x, o.y, o.z, o.ancho, o.alto, o.fondo, o.dinamico && o.activo,
      o.solido && o.activo && o.forma !== 'vacio' && !exacta(o), o.gravedad, o.rebote, o.friccion, o.masa);
    o.malla.position.set(o.x, o.y, o.z);
    o.malla.scale.set(o.ancho, o.alto, o.fondo);
    // Al jugar solo se pisa el giro si cambia el dato, para respetar lo que hagan los scripts
    const giroDato = o.rot.join();
    if (!jugando || o.rotVista !== giroDato) { o.malla.rotation.set(...o.rot); o.rotVista = giroDato; }
    // Comparar valores directamente evita crear cadenas por objeto y paso de física.
    const h = o.huella = {};
    for (const k of camposFisica) h[k] = o[k];
    h.rot = o.rot.slice();
    cajasMapa(o);
  }
  const huella = o => [o.x, o.y, o.z, o.ancho, o.alto, o.fondo, o.activo, o.solido, o.dinamico, o.rot, o.colision, o.mapa].join();
  const camposFisica = ['x','y','z','ancho','alto','fondo','activo','solido','dinamico','colision','mapa','gravedad','rebote','friccion','masa'];
  function cambioFisico(o) {
    const h = o.huella;
    if (!h?.rot) return true;
    for (const k of camposFisica) if (o[k] !== h[k]) return true;
    return h.rot[0] !== o.rot[0] || h.rot[1] !== o.rot[1] || h.rot[2] !== o.rot[2];
  }

  const maxAniso = Math.max(1, renderer.capabilities.getMaxAnisotropy());
  function filtrar(t) {
    if (!t || t.isCompressedTexture || t.isVideoTexture || t.mipmaps?.length) return;
    const { filtroTextura: filtro, mipmaps, anisotropia } = ajustes.graficos;
    const mag = filtro === 'nearest' ? THREE.NearestFilter : THREE.LinearFilter;
    const min = !mipmaps ? mag : filtro === 'nearest' ? THREE.NearestMipmapNearestFilter
      : filtro === 'bilinear' ? THREE.LinearMipmapNearestFilter : THREE.LinearMipmapLinearFilter;
    const aniso = filtro === 'anisotropico' && mipmaps ? Math.min(maxAniso, +anisotropia || 1) : 1;
    if (t.magFilter === mag && t.minFilter === min && t.anisotropy === aniso && t.generateMipmaps === mipmaps) return;
    Object.assign(t, { magFilter: mag, minFilter: min, anisotropy: aniso, generateMipmaps: mipmaps });
    t.needsUpdate = true;
  }
  function filtrarMaterial(mat) {
    if (Array.isArray(mat)) return mat.forEach(filtrarMaterial);
    if (!mat) return;
    for (const k of ['map','normalMap','roughnessMap','metalnessMap','aoMap','emissiveMap','bumpMap','alphaMap']) filtrar(mat[k]);
  }
  const _texImagen = new Map();
  function texturaImagen(src, clave = src) {
    if (_texImagen.has(clave)) return _texImagen.get(clave);
    const t = cargadorTex.load(src, () => { t.needsUpdate = true; });
    t.colorSpace = THREE.SRGBColorSpace;
    _texImagen.set(clave, t);
    return t;
  }

  function aplicarAspecto(o) {
    const m = o.malla.material;
    if (esFijo(o)) {
      m.color.set(o.tipo === 'jugador' ? '#33ddff' : '#ffcc33'); m.emissive.copy(m.color); m.wireframe = true;
      o.malla.layers.set(1); o.malla.castShadow = false; o.malla.visible = !o.oculto;
      return;
    }
    m.color.set(o.color); m.emissive.set(o.emision);
    m.roughness = o.rugosidad; m.metalness = o.metalico;
    m.opacity = o.opacidad; m.transparent = o.opacidad < 1;
    m.wireframe = o.alambre; m.flatShading = o.facetado;
    m.side = ['tubo', 'semiesfera'].includes(o.forma) ? THREE.DoubleSide : THREE.FrontSide;
    m.clearcoat = o.barniz; m.transmission = o.transmision; m.ior = o.ior; m.thickness = o.transmision;
    m.iridescence = o.iridiscencia; m.sheen = o.terciopelo; m.emissiveIntensity = o.brilloEmision;
    const clave = o.textura === 'imagen' ? o.imagenData : o.textura;
    if (o.malla.userData.claveTextura !== clave) {
      o.malla.userData.claveTextura = clave;
      m.map?.dispose();
      m.map = null;
      if (o.textura === 'imagen' && o.imagenData) {
        m.map = texturaImagen(o.imagenData).clone();
      } else if (o.textura !== 'ninguna' && o.textura !== 'imagen') m.map = dibujarTextura(o.textura).clone();
    }
    if (m.map) {
      m.map.wrapS = m.map.wrapT = THREE.RepeatWrapping;
      m.map.repeat.set(o.repetir, o.repetir);
      m.map.rotation = o.texGiro;
      m.map.offset.set(o.texX, o.texY);
      filtrar(m.map);
    }
    m.bumpMap = m.map; m.bumpScale = o.relieve;
    m.needsUpdate = true;

    // Si hay un modelo de Blender cargado, aplica overrides visuales sin borrar sus texturas originales
    const modelo = o.malla.getObjectByName('__modelo');
    if (modelo) {
      const tieneOverrideMapa = !!m.map;
      // Sin cambios de material, conserva intactos los materiales/texturas de Blender (y el compartido)
      const sinCambios = !tieneOverrideMapa && o.emision === '#000000' && o.opacidad === 1 && !o.alambre;
      modelo.traverse(n => {
        if (!n.isMesh) return;
        n.castShadow = n.receiveShadow = o.sombra;
        n.visible = o.visible;
        filtrarMaterial(n.material);
        if (sinCambios && n.userData.materialOriginal) {
          for (const mat of [].concat(n.material)) if (!mat.userData._compartido) mat.dispose();
          n.material = n.userData.materialOriginal;
          delete n.userData.materialOriginal;
        }
        if (sinCambios) return;
        n.userData.materialOriginal ??= n.material;
        // Si se va a modificar un material compartido, se clona para no afectar otras piezas
        const aplicarA = (mat) => {
          if (!mat) return mat;
          if (mat.userData._compartido) mat = materialPropio(mat);
          if (!mat.userData._base) mat.userData._base = { color: mat.color?.clone?.(), emissive: mat.emissive?.clone?.(), opacity: mat.opacity, transparent: mat.transparent, wireframe: mat.wireframe, emissiveIntensity: mat.emissiveIntensity, map: mat.map ?? null };
          // La textura elegida en el inspector pisa la del modelo; si no, se conserva la de Blender
          if ('map' in mat) {
            mat.map = tieneOverrideMapa ? m.map : mat.userData._base.map;
            if (tieneOverrideMapa && mat.map) {
              mat.map.wrapS = mat.map.wrapT = THREE.RepeatWrapping;
              mat.map.repeat.set(o.repetir, o.repetir);
              mat.map.rotation = o.texGiro;
              mat.map.offset.set(o.texX, o.texY);
            }
          }
          if (mat.color) mat.color.copy(tieneOverrideMapa ? m.color : (mat.userData._base.color ?? mat.color));
          if (mat.emissive) mat.emissive.copy(o.emision !== '#000000' ? m.emissive : (mat.userData._base.emissive ?? mat.emissive));
          if ('emissiveIntensity' in mat) mat.emissiveIntensity = o.emision !== '#000000' ? o.brilloEmision : (mat.userData._base.emissiveIntensity ?? 1);
          mat.opacity = o.opacidad;
          mat.transparent = o.opacidad < 1 || !!mat.userData._base.transparent;
          mat.wireframe = o.alambre;
          mat.needsUpdate = true;
          return mat;
        };
        if (Array.isArray(n.material)) n.material = n.material.map(aplicarA);
        else n.material = aplicarA(n.material);
      });
    }

    delete o.malla.userData._sombraActiva;
    o.malla.castShadow = o.malla.receiveShadow = o.sombra;
    o.malla.visible = o.activo && !o.oculto && (o.forma === 'vacio' ? false : o.visible);
    let luz = o.malla.userData.luz;
    if (o.luz && !luz) escena.add(luz = o.malla.userData.luz = new THREE.PointLight());
    if (luz) {
      luz.intensity = o.activo && !o.oculto ? o.luz : 0;
      luz.color.set(o.colorLuz); luz.distance = o.alcanceLuz; luz.position.copy(o.malla.position);
    }
  }

  const esFijo = o => o?.tipo === 'jugador' || o?.tipo === 'camara';
  function colocarMarcadores() {
    const j = ajustes.jugador;
    for (const o of objetos.filter(esFijo)) {
      if (o.tipo === 'jugador') Object.assign(o, { x: j.inicioX, y: j.inicioY + 1, z: j.inicioZ, ancho: 0.8, alto: 2, fondo: 0.8 });
      else {
        // La transformación del marcador de cámara es configuración del usuario;
        // no recalcularla al iniciar/mover el marcador del jugador.
        o.malla.position.set(o.x, o.y, o.z); o.malla.rotation.set(...(o.rot ?? [0, 0, 0])); o.malla.scale.set(o.ancho, o.alto, o.fondo);
        continue;
      }
      o.malla.position.set(o.x, o.y, o.z); o.malla.scale.set(o.ancho, o.alto, o.fondo);
    }
  }
  const controladorJugador = 'scripts/controlador-jugador.js';
  const codigoControladorJugador = `// Controlador estándar del personaje.\n// Este script se ejecuta solo para el objeto Jugador.\nif (objeto.tipo === 'jugador') api.controlarJugador(objeto, dt);\n`;

  // Añade la plantilla jugable solo cuando se solicita explícitamente.
  function asegurarBase(conSuelo = true) {
    const g = ajustes.graficos;
    archivos[controladorJugador] ??= codigoControladorJugador;
    for (const [tipo, nombre] of [['jugador', 'Jugador'], ['camara', 'Cámara']])
      if (!objetos.some(o => o.tipo === tipo)) crear({ tipo, nombre, solido: false });
    const jugador = objetos.find(o => o.tipo === 'jugador');
    if (jugador && !jugador.scripts.includes(controladorJugador)) jugador.scripts.unshift(controladorJugador);
    if (conSuelo && !objetos.some(o => o.etiqueta === 'plataforma'))
      crear({ tipo: 'suelo', nombre: 'Suelo', etiqueta: 'plataforma', capa: 'Entorno', estatico: true, y: -1, alto: 2,
        ancho: g.tamanoSuelo, fondo: g.tamanoSuelo, color: g.suelo, oculto: !g.verSuelo, solido: true,
        ...(archivos[g.sueloImg] ? { textura: 'imagen', imagenData: archivos[g.sueloImg], color: '#ffffff', repetir: 20 } : {}) });
  }

  function crear(props = {}) {
    if (esFijo(props) && objetos.some(o => o.tipo === props.tipo)) return null;
    const id = fisicas.crear();
    if (id < 0) { motor.registrar('aviso', 'Se ha alcanzado el máximo de 32768 cuerpos'); return null; }
    const { id: _i, malla: _m, huella: _h, origen: _o, base: _b, rotVista: _r, ...limpio } = props;
    const o = { ...porDefecto(), nombre: 'Objeto ' + (id + 1), ...copiar(limpio), id };
    o.uid ||= nuevoUid();
    if (o.tipo === 'jugador') {
      archivos[controladorJugador] ??= codigoControladorJugador;
      o.scripts ??= [];
      if (!o.scripts.includes(controladorJugador)) o.scripts.unshift(controladorJugador);
    }
    o.malla = new THREE.Mesh((formas[o.forma] ?? formas.caja)(), new THREE.MeshPhysicalMaterial());
    o.malla.userData.objeto = o;
    escena.add(o.malla);
    objetos.push(o);
    presentes.add(o);
    delete o.listo;
    if (esFijo(o)) colocarMarcadores();
    aplicarFisica(o); o.listo = true; aplicarAspecto(o); montarParticulas(o); montarRotulo(o); moverRotulo(o);
    if (o.modelo) encolar(o);
    motor.alCrearse(o);
    return o;
  }

  function quitar(o) {
    const i = objetos.at(-1)===o ? objetos.length-1 : objetos.indexOf(o);
    if (i < 0) return;
    presentes.delete(o);
    soltarCajas(o);
    quitarHijo(o, 'particulas'); quitarHijo(o, 'rotulo');
    o.malla.userData.luz?.removeFromParent();
    // No disponer geometrías ni texturas compartidas (cache de formas/texturas/modelos)
    if (![..._geoCache.values()].includes(o.malla.geometry)) o.malla.geometry.dispose();
    o.malla.material.map?.dispose();
    o.malla.material.dispose();
    // Solo disponer materiales propios (clonados para aplicar overrides); las geometrías se reutilizan
    const modelo = o.malla.getObjectByName('__modelo');
    if (modelo) modelo.traverse(n => {
      if (!n.isMesh) return;
      const mats = Array.isArray(n.material) ? n.material : [n.material];
      for (const mat of mats) { if (mat && !mat.userData?._compartido) mat.dispose(); }
    });
    escena.remove(o.malla);
    fisicas.quitar(o.id);
    objetos.splice(i, 1);
  }

  function cambiarForma(o, forma) {
    o.forma = forma;
    const vieja = o.malla.geometry;
    const nueva = (formas[forma] ?? formas.caja)();
    o.malla.geometry = nueva;
    // Solo dispose si no es una geometría compartida del cache
    if (vieja && ![..._geoCache.values()].includes(vieja)) vieja.dispose();
    aplicarFisica(o); aplicarAspecto(o);
  }

  const mallasDe = m => { const l = []; m.updateMatrixWorld(true); m.traverse(h => { if (h.isMesh) l.push(h); }); return l; };
  const horneadas = new WeakMap();
  const suelta = h => {
    if (!horneadas.has(h)) horneadas.set(h, h.geometry.clone().applyMatrix4(h.matrixWorld));
    return new THREE.Mesh(horneadas.get(h), h.material);
  };
  let cadena = Promise.resolve(), pendientes = 0, hechas = 0, ultimaPausa = 0;
  const respiro = async () => {
    if (performance.now() - ultimaPausa < 40) return;
    await new Promise(ok => setTimeout(ok));
    ultimaPausa = performance.now();
  };
  function encolar(o) {
    pendientes++;
    cadena = cadena.then(async () => {
      await cargarModelo(o);
      motor.alCarga(++hechas, pendientes);
      if (hechas === pendientes) hechas = pendientes = 0;
      await respiro();
    });
  }
  // Resuelve texturas externas de FBX/OBJ/GLTF contra las imágenes guardadas en el proyecto
  const gestorModelos = new THREE.LoadingManager();
  let mapaTexturas = new Map();
  function actualizarMapaTexturas() {
    mapaTexturas = new Map();
    for (const [ruta, datos] of Object.entries(archivos))
      if (esImagen(ruta) && typeof datos === 'string' && datos.startsWith('data:')) {
        mapaTexturas.set(ruta.toLowerCase(), datos);
        mapaTexturas.set(ruta.split('/').pop().toLowerCase(), datos);
      }
  }
  gestorModelos.setURLModifier(url => {
    if (!url || url.startsWith('data:') || url.startsWith('blob:')) return url;
    let limpio;
    try { limpio = decodeURI(url.split('?')[0]).replace(/\\/g, '/').toLowerCase(); } catch { return url; }
    if (mapaTexturas.has(limpio)) return mapaTexturas.get(limpio);
    const base = limpio.split('/').pop();
    if (mapaTexturas.has(base)) return mapaTexturas.get(base);
    for (const [k, v] of mapaTexturas) if (k.endsWith('/' + base)) return v;
    return url;
  });
  const abiertos = new Map(), cargadorTex = new THREE.TextureLoader(gestorModelos), cargadorGltf = new GLTFLoader(gestorModelos),
    cargadorObj = new OBJLoader(gestorModelos), cargadorFbx = new FBXLoader(gestorModelos), cargadorStl = new STLLoader(gestorModelos);
  function abrirModelo(n) {
    const datos = archivos[n];
    const anterior = abiertos.get(n);
    if (anterior?.datos === datos) return anterior.modelo;
    actualizarMapaTexturas();
    const modelo = leerModelo(n).catch(error => {
      if (abiertos.get(n)?.modelo === modelo) abiertos.delete(n);
      throw error;
    });
    abiertos.set(n, { datos, modelo });
    return modelo;
  }
  async function leerModelo(n) {
    const texto = !archivos[n].startsWith('data:');
    const d = texto ? archivos[n] : await (await fetch(archivos[n])).arrayBuffer();
    if (/\.obj$/i.test(n)) return cargadorObj.parse(d);
    if (/\.fbx$/i.test(n)) return cargadorFbx.parse(d, '');
    if (/\.stl$/i.test(n)) return new THREE.Mesh(cargadorStl.parse(d), new THREE.MeshStandardMaterial({ color: 0xbbbbbb }));
    const g = await cargadorGltf.parseAsync(d, '');
    g.scene.animations = g.animations;
    return g.scene;
  }

  async function cargarModelo(o) {
    if (!archivos[o.modelo]) return motor.registrar('aviso', 'Falta el modelo ' + o.modelo);
    try {
      const entero = await abrirModelo(o.modelo);
      if (!presentes.has(o)) return;
      const h = o.pieza >= 0 ? (entero.userData.mallas ??= mallasDe(entero))[o.pieza] : null;
      if (o.pieza >= 0 && !h) return motor.registrar('aviso', 'El modelo ya no tiene la pieza de ' + o.nombre);
      const m = h ? suelta(h) : clonarEsqueleto(entero);
      if (!presentes.has(o)) return;
      const limites = new THREE.Box3().setFromObject(m), t = limites.getSize(new THREE.Vector3()), c = limites.getCenter(new THREE.Vector3());
      const g = new THREE.Group();
      g.name = '__modelo';
      g.add(m); m.position.sub(c);
      g.scale.set(1 / (t.x || 1), 1 / (t.y || 1), 1 / (t.z || 1));
      m.traverse(n => {
        if (!n.isMesh) return;
        n.castShadow = n.receiveShadow = true;
        n.frustumCulled = true;
        const mats = Array.isArray(n.material) ? n.material : [n.material];
        for (const mat of mats) {
          if (!mat) continue;
          // Asegura que las texturas embebidas de Blender/GLB se vean con el color correcto
          for (const k of ['map', 'emissiveMap']) if (mat[k]) { mat[k].colorSpace = THREE.SRGBColorSpace; mat[k].needsUpdate = true; }
          mat.needsUpdate = true;
        }
      });
      compartirMateriales(m);
      // Quita modelo previo si se recarga
      const previo = o.malla.getObjectByName('__modelo');
      if (previo) { previo.removeFromParent(); o.malla.updateMatrixWorld(true); }
      o.malla.material.visible = false;
      o.malla.add(g);
      if (o.nuevo) {
        delete o.nuevo;
        Object.assign(o, { ancho: t.x || 1, alto: t.y || 1, fondo: t.z || 1, y: (t.y || 1) / 2 }, o.pieza >= 0 ? { x: c.x, y: c.y, z: c.z } : {});
      }
      aplicarFisica(o);
      aplicarAspecto(o);
      if (!h) {
        const clips = new Map((entero.animations ?? []).map((clip,i)=>[clip.name || `Clip ${i+1}`,clip]));
        animadores.set(o,{raiz:m,clips,mezcla:new THREE.AnimationMixer(m)});
        for (const clip of o.clipsExternos ?? []) clips.set(clip.name,THREE.AnimationClip.parse(clip));
      }
      motor.alModelo(o);
    } catch (e) { motor.registrar('error', 'No se pudo cargar ' + o.modelo + ': ' + e.message); }
  }

  const animadores = new WeakMap();
  motor.clips = o => Array.from(animadores.get(o)?.clips.keys() ?? []);
  motor.importarClips = async (o, nombre, datos) => {
    const a = animadores.get(o);
    if (!a) throw Error('Selecciona un modelo completo ya cargado.');
    const ext = nombre.split('.').pop().toLowerCase();
    let clips;
    if (ext === 'bvh') clips = [new BVHLoader().parse(new TextDecoder().decode(datos)).clip];
    else if (ext === 'fbx') clips = cargadorFbx.parse(datos,'').animations;
    else clips = (await cargadorGltf.parseAsync(datos,'')).animations;
    const nuevos = [];
    for (const clip of clips) {
      const pistas = clip.tracks.filter(t=>{
        const {nodeName,propertyName} = THREE.PropertyBinding.parseTrackName(t.name);
        const nodo = nodeName && THREE.PropertyBinding.findNode(a.raiz,nodeName);
        return nodo && propertyName in nodo;
      });
      if (!pistas.length) continue;
      const base = !clip.name || clip.name==='animation' ? nombre.replace(/\.\w+$/,'') : clip.name;
      let n=base, i=2;
      while (a.clips.has(n)) n=`${base} (${i++})`;
      const compatible = new THREE.AnimationClip(n,clip.duration,pistas);
      a.clips.set(n,compatible);
      (o.clipsExternos ??= []).push(THREE.AnimationClip.toJSON(compatible));
      nuevos.push(n);
      if (pistas.length!==clip.tracks.length) motor.registrar('aviso',`${n}: ${pistas.length}/${clip.tracks.length} pistas compatibles`);
    }
    if (!nuevos.length) throw Error('No hay pistas compatibles. Comprueba los nombres de huesos y nodos.');
    o.clipInicial = nuevos[0];
    return nuevos;
  };
  function reproducir(o,nombre,bucle=true,velocidad=1,transicion=0.15) {
    const a=animadores.get(o), clip=a?.clips.get(nombre);
    if (!clip) return false;
    const accion=a.mezcla.clipAction(clip);
    if (a.actual===accion && accion.isRunning()) return true;
    if (a.actual && a.actual!==accion) a.actual.fadeOut(transicion);
    accion.reset().setEffectiveTimeScale(velocidad).setEffectiveWeight(1);
    accion.setLoop(bucle?THREE.LoopRepeat:THREE.LoopOnce,bucle?Infinity:1);
    accion.clampWhenFinished=!bucle;
    accion.fadeIn(transicion).play();
    a.actual=accion;
    return true;
  }
  // Las animaciones de Blender se muestrean y pasan al Animator de cada pieza
  function animacionesDe(modelo, malla, o) {
    const base = malla.matrixWorld.clone(), inversa = base.clone().invert(), salida = [];
    for (const clip of modelo.animations ?? []) {
      const mezcla = new THREE.AnimationMixer(modelo), accion = mezcla.clipAction(clip), n = Math.min(48, Math.max(8, Math.ceil(clip.duration * 12)));
      accion.play();
      const claves = [];
      let antes = [0, 0, 0], mueve = false;
      for (let i = 0; i <= n; i++) {
        accion.time = i / n * clip.duration; mezcla.update(0); modelo.updateMatrixWorld(true);
        const delta = malla.matrixWorld.clone().multiply(inversa), p = new THREE.Vector3(), q = new THREE.Quaternion(), s = new THREE.Vector3();
        delta.decompose(p, q, s);
        if (delta.elements.some((e, k) => Math.abs(e - (k % 5 ? 0 : 1)) > 1e-3)) mueve = true;
        const e = new THREE.Euler().setFromQuaternion(q);
        antes = [e.x, e.y, e.z].map((a, k) => a + Math.round((antes[k] - a) / (2 * Math.PI)) * 2 * Math.PI);
        const c = new THREE.Vector3(o.x, o.y, o.z).applyMatrix4(delta);
        claves.push({ ...fotograma(o), t: i / n * clip.duration, suave: 'lineal', x: c.x, y: c.y, z: c.z, rot: antes, ancho: o.ancho * s.x, alto: o.alto * s.y, fondo: o.fondo * s.z });
      }
      accion.stop(); mezcla.uncacheRoot(modelo); modelo.updateMatrixWorld(true);
      if (mueve) salida.push({ nombre: clip.name, duracion: clip.duration || 1, modo: 'bucle', inicio: 'jugar', claves });
    }
    return salida;
  }

  // Cada malla del archivo pasa a ser un objeto. Prefijos: col_ invisible, din_ se mueve, nc_ sin colisión
  async function importarPiezas(ruta, avance = () => {}) {
    const modelo = await abrirModelo(ruta), mallas = mallasDe(modelo);
    if (!mallas.length) throw new Error('El archivo no tiene mallas');
    const grupo = crear({ nombre: ruta.split('/').pop().replace(/\.\w+$/, ''), forma: 'vacio', solido: false, y: 0 });
    const piezas = [], grupos = [], hechos = new Map([[modelo, grupo?.uid]]);
    // Reproduce la jerarquía de Blender: cada nodo con hijos es un objeto desplegable
    const padreDe = nodo => {
      const n = nodo.parent;
      if (!n || n === modelo) return grupo?.uid;
      if (!hechos.has(n)) {
        const p = n.getWorldPosition(new THREE.Vector3());
        const g = crear({ nombre: n.name || 'Grupo', forma: 'vacio', solido: false, x: p.x, y: p.y, z: p.z, padre: padreDe(n) });
        hechos.set(n, g?.uid); grupos.push(g);
      }
      return hechos.get(n);
    };
    const animados = new Set((modelo.animations ?? []).flatMap(c => c.tracks.map(t => THREE.PropertyBinding.parseTrackName(t.name).nodeName)));
    const seMueve = n => !!n && (animados.has(n.name) || animados.has(n.uuid) || seMueve(n.parent));
    for (const [i, h] of mallas.entries()) {
      avance(i / mallas.length); await respiro();
      const nombre = h.name || 'Pieza ' + (i + 1), din = /^din_/i.test(nombre);
      const o = crear({ nombre, padre: padreDe(h), dinamico: din, colision: din ? 'caja' : 'malla',
        solido: !/^nc_/i.test(nombre), visible: !/^col_/i.test(nombre), rebote: 0.1 });
      if (!o) break;
      Object.assign(o, { modelo: ruta, pieza: i, nuevo: true });
      await cargarModelo(o);
      o.anims = seMueve(h) ? animacionesDe(modelo, h, o) : [];
      hechos.set(h, o.uid);
      piezas.push(o);
    }
    return [grupo, ...piezas, ...grupos].filter(Boolean);
  }

  // Ajustes globales: mundo, cielo, cámara, gráficos y jugador
  let claveAssets = '', filtroAnterior;
  function aplicarAjustes() {
    const { mundo, vista, reflejos, raytracing, efectos, jugador, graficos, audio } = ajustes;
    const filtro = [graficos.filtroTextura, graficos.mipmaps, graficos.anisotropia].join();
    if (filtro !== filtroAnterior) {
      for (const o of objetos) o.malla.traverse(n => filtrarMaterial(n.material));
      filtroAnterior = filtro;
    }
    for (const a of sonando) {
      a.muted = motor.silencio || audio.silencio;
      a.volume = Math.min(1, a.volumenBase * audio.maestro * (a.loop ? audio.musica : audio.efectos));
    }
    fisicas.mundo(mundo.gravedad, mundo.salto);
    fisicas.capsula(mundo.radio, mundo.altoCuerpo, mundo.escalon);
    fondo.set(vista.fondo); escena.fog.color.set(vista.nieblaColor ?? vista.fondo);
    if (vista.nieblaLineal) { escena.fog = new THREE.Fog(vista.nieblaColor ?? vista.fondo, vista.nieblaCerca, vista.nieblaLejos); }
    else { escena.fog = new THREE.FogExp2(vista.nieblaColor ?? vista.fondo, vista.niebla); }
    renderer.toneMapping = tonos[graficos.tono] ?? THREE.ACESFilmicToneMapping;
    renderer.toneMappingExposure = THREE.MathUtils.clamp(Number(vista.exposicion) || 1, 0.1, 1.5);
    ajustarResolucion(1);
    renderer.shadowMap.enabled = !!vista.sombras;
    renderer.shadowMap.needsUpdate = true;
    sol.shadow.normalBias = graficos.sesgoNormal ?? 0.025;
    sol.shadow.bias = graficos.sesgo ?? -0.00015;
    const radio = graficos.radioSombras ?? 40;
    Object.assign(sol.shadow.camera, { left: -radio, right: radio, top: radio, bottom: -radio, far: 4 * radio + 80 });
    sol.shadow.camera.updateProjectionMatrix();
    sol.castShadow = vista.sombras; sol.intensity = ajustes.sol; sol.color.set(graficos.colorSol);
    sol.shadow.radius = graficos.sombraSuave;
    const mapa = Math.max(256, Math.min(4096, Number(graficos.sombraTam) || 2048));
    if (sol.shadow.mapSize.x !== mapa) { sol.shadow.mapSize.set(mapa, mapa); sol.shadow.map?.dispose(); sol.shadow.map = null; }
    renderer.shadowMap.type = graficos.sombraTipo === 'dura' ? THREE.BasicShadowMap : graficos.sombraTipo === 'pcf' ? THREE.PCFShadowMap : THREE.PCFSoftShadowMap;
    ambiente.intensity = THREE.MathUtils.clamp(Number(graficos.ambiente) || 0, 0, 2);
    ambiente.color.set(graficos.colorAmbiente ?? '#ffffff');
    escena.environmentIntensity = THREE.MathUtils.clamp(Number(reflejos.entorno) || 0, 0, 1.5);
    const t = graficos.tamanoSuelo;
    suelo.scale.set(t, t, 1); espejo.scale.set(t, t, 1); rejilla.scale.set(t, 1, t);
    rejilla.material.color?.set?.(graficos.rejillaColor ?? '#6a7a8a');
    rejilla.material.opacity = graficos.rejillaOpacidad ?? 0.45; rejilla.material.transparent = (graficos.rejillaOpacidad ?? 0.45) < 1;
    suelo.visible = false;
    colocarMarcadores(); espejo.visible = reflejos.espejo;
    rejilla.visible = graficos.rejilla;
    // Varias luces importadas y un bloom bajo pueden saturar todo el viewport.
    // Se conservan los controles, pero con límites seguros para evitar blanco total.
    brillo.enabled = !!efectos.bloom;
    brillo.strength = THREE.MathUtils.clamp(Number(efectos.fuerza) || 0, 0, 1.25);
    brillo.threshold = Math.max(1, Number(graficos.umbral) || 0.85);
    brillo.radius = THREE.MathUtils.clamp(Number(graficos.radio) || 0, 0, 1);
    ssao.enabled = !!efectos.ssao; ssao.kernelRadius = efectos.ssaoRadio ?? 4; ssao.output = SSAOPass.OUTPUT.Default; ssao.minDistance = 0.005; ssao.maxDistance = 0.1;
    dof.enabled = !!efectos.dof; dof.materialBokeh.uniforms.focus.value = efectos.dofFoco ?? 18; dof.materialBokeh.uniforms.aperture.value = efectos.dofApertura ?? 0.00008; dof.materialBokeh.uniforms.maxblur.value = efectos.dofMax ?? 0.01;
    // El editor sigue usando WebGL para interacción. Mientras la superficie
    // Vulkan no esté integrada en Electron, RT hardware se previsualiza con
    // SSR para que el ajuste no parezca roto ni deje la escena sin reflejos.
    const previewSSR = !!raytracing?.previewSSR && !!raytracing?.habilitado && raytracing?.backend !== 'Raster fallback';
    ssr.enabled = !!reflejos.ssr || (previewSSR && raytracing.reflejos);
    pasoRender.enabled = !ssr.enabled;
    ssr.opacity = reflejos.ssrFuerza ?? 0.45;
    ssr.maxDistance = reflejos.ssrMaxDist ?? 30;
    ssr.thickness = reflejos.ssrGrosor ?? 0.1;
    ssr.blur = reflejos.ssrDesenfoque !== false;
    fxaa.enabled = efectos.fxaa !== false;
    vineta.enabled = efectos.vineta !== false; vineta.uniforms.darkness.value = efectos.vinetaOscuridad ?? 1.1; vineta.uniforms.offset.value = efectos.vinetaOffset ?? 0.1;
    granoPass.enabled = !!efectos.grano; granoPass.uniforms.cantidad.value = Math.min(0.3, (efectos.grano ?? 0) / 100);
    aberracionPass.enabled = !!efectos.aberracion; aberracionPass.uniforms.cantidad.value = Math.min(0.02, (efectos.aberracion ?? 0) / 5000);
    colorPass.enabled = !!((efectos.brilloImg ?? 0) || (efectos.contraste ?? 1) !== 1 || (efectos.saturacion ?? 1) !== 1 || (efectos.posterizar ?? 0) > 1 || (efectos.scanlines ?? 0) > 0 || (efectos.tinteFuerza ?? 0) > 0 || (efectos.nitidez ?? 0) > 0);
    colorPass.uniforms.brillo.value = efectos.brilloImg ?? 0; colorPass.uniforms.contraste.value = efectos.contraste ?? 1; colorPass.uniforms.saturacion.value = efectos.saturacion ?? 1;
    colorPass.uniforms.tinte.value.set(efectos.tinte ?? '#ffffff'); colorPass.uniforms.tinteFuerza.value = efectos.tinteFuerza ?? 0;
    colorPass.uniforms.posterizar.value = efectos.posterizar ?? 0; colorPass.uniforms.scanlines.value = efectos.scanlines ?? 0;
    colorPass.uniforms.nitidez.value = efectos.nitidez ?? 0;
    camara.fov = ajustes.fov; camara.near = vista.near ?? 0.1; camara.far = vista.far ?? 1000; camara.updateProjectionMatrix();
    personaje.scale.setScalar(jugador.escala);
    torso.material.color.set(jugador.camisa);
    [piernaI, piernaD].forEach(x => x.children[0].material.color.set(jugador.pantalon));
    [cabeza, brazoI.children[0], brazoD.children[0]].forEach(x => x.material.color.set(jugador.piel));
    personaje.visible = jugador.visible;
    if (!jugando) colocarEnInicio();
    horaDelDia(efectos.hora, false);
    aplicarAssets();
  }
  function horaDelDia(h, forzar) {
    if (!forzar && !ajustes.efectos.cicloDia && h === 14) { sol.position.set(15, 30, 12); return; }
    const a = (h - 6) / 12 * Math.PI, dia = Math.max(0, Math.sin(a));
    sol.position.set(Math.cos(a) * 30, Math.max(2, dia * 30), 12);
    sol.intensity = ajustes.sol * (0.05 + dia);
    fondo.setHex(0x05060f).lerp(new THREE.Color(0x87b5e8), dia);
    escena.fog.color.set(ajustes.vista.nieblaColor ?? fondo.getStyle());
    if (!ajustes.graficos.cieloProcedural) escena.fog.color.copy(fondo);
    if (ajustes.graficos.cieloProcedural) aplicarAssets();
  }
  function aplicarAssets() {
    const { graficos } = ajustes;
    const clave = [graficos.sueloImg, graficos.cieloImg, graficos.cieloProcedural, graficos.turbidez, graficos.rayleigh, graficos.mie, graficos.mieDir].join('|');
    const color = () => suelo.material.color.set(suelo.material.map ? '#ffffff' : graficos.suelo);
    color();
    if (clave !== claveAssets) {
      claveAssets = clave;
      const tSuelo = archivos[graficos.sueloImg] ? texturaImagen(archivos[graficos.sueloImg], 'suelo:' + graficos.sueloImg) : null;
      if (tSuelo) { tSuelo.wrapS = tSuelo.wrapT = THREE.RepeatWrapping; tSuelo.repeat.set(20, 20); filtrar(tSuelo); }
      suelo.material.map = tSuelo; suelo.material.needsUpdate = true; color();
      const tCielo = archivos[graficos.cieloImg] ? texturaImagen(archivos[graficos.cieloImg], 'cielo:' + graficos.cieloImg) : null;
      if (tCielo) tCielo.mapping = THREE.EquirectangularReflectionMapping;
      escena.userData._tCielo = tCielo;
    }
    if (graficos.cieloProcedural) {
      cielo.visible = true;
      const u = cielo.material.uniforms;
      u.turbidity.value = graficos.turbidez ?? 8;
      u.rayleigh.value = graficos.rayleigh ?? 2;
      u.mieCoefficient.value = graficos.mie ?? 0.005;
      u.mieDirectionalG.value = graficos.mieDir ?? 0.8;
      // Posición del sol en el cielo
      const angulo = ((ajustes.efectos.hora ?? 14) - 6) * Math.PI / 12;
      u.sunPosition.value.set(Math.cos(angulo), Math.sin(angulo), 0.4).normalize().multiplyScalar(450000);
      escena.background = null;
    } else {
      cielo.visible = false;
      escena.background = escena.userData._tCielo ?? fondo;
    }
  }
  function colocarEnInicio() {
    const j = ajustes.jugador;
    fisicas.reiniciar();
    fisicas.colocar(j.inicioX, j.inicioY, j.inicioZ);
    personaje.position.set(j.inicioX, j.inicioY, j.inicioZ);
    personaje.rotation.y = 0;
    for (const x of [piernaI, piernaD, brazoI, brazoD]) x.rotation.x = 0;
  }

  // Serialización (compatible con proyecto.json)
  let scriptsObjeto = new Set();
  function recordarScripts() {
    for (const o of objetos) for (const ruta of o.scripts) scriptsObjeto.add(ruta);
  }
  const datosEscena = () => {
    recordarScripts();
    const { sol: s, fov, ...resto } = ajustes;
    return { version: 3, scriptsObjeto:[...scriptsObjeto].filter(n=>n in archivos), objetos: objetos.map(({ id, malla, huella, origen, base, nuevo, imagen, rotVista, relojes, listo, tocando, ...o }) => o), ...resto, sol: s, fov };
  };
  const serializar = (conArchivos = true) => JSON.stringify(conArchivos ? { ...datosEscena(), archivos } : datosEscena());
  function cargar(texto) {
    const d = typeof texto === 'string' ? JSON.parse(texto) : texto;
    if (d.archivos) scriptsObjeto=new Set(d.scriptsObjeto??[]);
    else recordarScripts();
    for (let i = objetos.length - 1; i >= 0; i--) quitar(objetos[i]);
    if (d.archivos) archivos = d.archivos;
    actualizarMapaTexturas();
    const base = ajustesPorDefecto();
    ajustes.entrada = {...base.entrada,...d.entrada,acciones:{...base.entrada.acciones,...d.entrada?.acciones}};
    for (const k of ['mundo', 'vista', 'reflejos', 'raytracing', 'efectos', 'jugador', 'graficos', 'audio', 'depuracion', 'rendimiento', 'interfaz', 'jugabilidad']) Object.assign(ajustes[k], base[k], d[k] ?? {});
    ajustes.sol = d.sol ?? base.sol; ajustes.fov = d.fov ?? base.fov;
    for (const p of d.objetos ?? []) crear(p);
    // Los proyectos nuevos pueden estar completamente vacíos. Solo se
    // reconstruye la plantilla automática de versiones antiguas.
    if ((d.version ?? 1) < 2) asegurarBase(true);
    aplicarAjustes();
  }

  // Ejecución del juego
  function compilar(nombre, args) {
    try { return { nombre, f: new Function(...args, 'api', archivos[nombre] + '\n//# sourceURL=' + encodeURI(nombre)) }; }
    catch (e) { throw new Error(nombre + ': ' + e.message); }
  }
  const api = {
    reproducir, clips: motor.clips,
    detenerClip: o => animadores.get(o)?.mezcla.stopAllAction(),
    accion: activa, pulsada: (n,o) => evento(pulsadas,n,o), soltada: (n,o) => evento(soltadas,n,o),
    eje, boton: i => dispositivo()?.buttons[i]?.value ?? 0,
    asignar: (o,n,k,b=-1) => { (o.acciones ??= {})[n] = [k,b]; },
    vibrar: (ms=150,fuerza=0.5) => {
      if (!ajustes.jugabilidad.vibracion) return;
      const v = THREE.MathUtils.clamp(fuerza,0,1);
      dispositivo()?.vibrationActuator?.playEffect?.('dual-rumble',{duration:THREE.MathUtils.clamp(ms,0,5000),strongMagnitude:v,weakMagnitude:v})?.catch(()=>{});
    },
    registrar: (...a) => motor.registrar('info', a.join(' ')),
    aviso: (...a) => motor.registrar('aviso', a.join(' ')),
    buscar: nombre => objetos.find(o => o.nombre === nombre),
    conEtiqueta: e => objetos.filter(o => o.etiqueta === e),
    crear: p => crear({ ...p }),
    destruir: o => { if (o) o.destruido = true; },
    sonido: (clip, volumen) => sonar(clip, volumen),
    mensaje: (texto, segundos = 3) => { estado.mensaje = texto; estado.finMensaje = tiempo + segundos; },
    sumar: n => { estado.puntos += n; },
    danar: n => { estado.vida -= n; },
    impulsar: (o, x, y, z) => fisicas.lanzar(o.id, x, y, z),
    distancia: (a, b) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z),
    animar: (o, nombre) => { if (o) (o.relojes ??= {})[nombre] = 0; },
    controlarJugador: (o, dt) => {
      if (!o || o.tipo !== 'jugador') return;
      const mando = entradaMando(dt);
      const t = (n,k) => Number(activa(n,o) || (ajustes.entrada.flechas && teclas.has(k)));
      const avance = t('avanzar','ArrowUp') - t('retroceder','ArrowDown') + mando.a;
      const lado = t('derecha','ArrowRight') - t('izquierda','ArrowLeft') + mando.l;
      _dirTmp.set(-Math.sin(giro) * avance + Math.cos(giro) * lado, 0,
        -Math.cos(giro) * avance - Math.sin(giro) * lado);
      if (_dirTmp.lengthSq() > 0) {
        _dirTmp.clampLength(0,1);
        _moveIntent.x = _dirTmp.x; _moveIntent.z = _dirTmp.z;
        _moveIntent.velocidad = activa('correr',o)
          ? ajustes.jugador.correr : ajustes.jugador.andar;
        const objetivo = Math.atan2(_dirTmp.x, _dirTmp.z);
        const dif = Math.atan2(Math.sin(objetivo - personaje.rotation.y), Math.cos(objetivo - personaje.rotation.y));
        personaje.rotation.y += dif * Math.min(1, 12 * dt);
        paso += dt * _moveIntent.velocidad * 2.5;
      }
    },
    get tiempo() { return tiempo; }
  };

  // Solo durante la partida: el editor y la física conservan los objetos individuales.
  const lotes = [], agrupadas = [];
  function prepararLotes() {
    const grupos = new Map();
    const lado = Math.max(8, +ajustes.rendimiento.tamanoSector || 64);
    for (const o of objetos) {
      const m = o.malla;
      if (!o.estatico || o.dinamico || esFijo(o) || o.modelo || m.material.map || o.transmision ||
          o.opacidad !== 1 || o.scripts.length || o.anims.length || o.comportamiento !== 'ninguno' ||
          o.giroX || o.giroY || o.giroZ || o.vaivenX || o.vaivenY || o.vaivenZ || o.vidaUtil ||
          m.children.length || o.forma === 'vacio' || Math.min(o.ancho,o.alto,o.fondo) <= 0) continue;
      const clave = [Math.floor(o.x/lado), Math.floor(o.z/lado), m.geometry.id, o.sombra, o.color,
        o.emision, o.brilloEmision, o.rugosidad, o.metalico, o.barniz, o.ior, o.iridiscencia,
        o.terciopelo, o.alambre, o.facetado].join('|');
      if (!grupos.has(clave)) grupos.set(clave, []);
      m.updateMatrix();
      grupos.get(clave).push({ m, matriz: m.matrix.clone(), version: m.material.version });
    }
    for (const piezas of grupos.values()) {
      if (piezas.length < 3) continue;
      const base = piezas[0].m;
      const lote = new THREE.InstancedMesh(base.geometry, base.material.clone(), piezas.length);
      piezas.forEach(({matriz}, i) => lote.setMatrixAt(i, matriz));
      lote.computeBoundingSphere();
      lote.visible = false;
      escena.add(lote);
      lotes.push({ lote, piezas });
    }
  }
  function mostrarLotes() {
    if (!ajustes.rendimiento.instancing || !ajustes.rendimiento.agruparGeometria) return;
    for (const { lote, piezas } of lotes) {
      const sombra = piezas[0].m.castShadow;
      // Si una pieza cambia, se oculta o cruza el límite de sombras, dibujar por separado.
      if (!piezas.every(({ m, matriz, version }) => {
        if (!m.visible || m.parent !== escena || m.children.length || m.geometry !== lote.geometry ||
            m.castShadow !== sombra || m.material.version !== version || !m.material.color.equals(lote.material.color)) return false;
        m.updateMatrix();
        return matriz.equals(m.matrix);
      })) continue;
      lote.visible = true;
      lote.castShadow = lote.receiveShadow = sombra;
      for (const { m } of piezas) { m.visible = false; agrupadas.push(m); }
    }
  }
  function jugar() {
    if (jugando) return true;
    if (pendientes) { motor.registrar('aviso', 'Espera a que terminen de cargar los modelos'); return false; }
    const escalaTiempo = Number(ajustes.mundo?.escalaTiempo);
    if (!Number.isFinite(escalaTiempo) || escalaTiempo <= 0) {
      ajustes.mundo.escalaTiempo = 1;
      motor.registrar('aviso', 'La escala de tiempo era demasiado baja; se restableció a 1x.');
    }
    copia = serializar(false);
    try {
      porObjeto = objetos.flatMap(o => o.scripts.filter(n => n in archivos)
        .map(n => ({ o, ...compilar(n, ['objeto', 'dt', 'objetos', 'personaje', 'teclas', 'estado']) })));
      globales = Object.keys(archivos).filter(n => n.endsWith('.js') && n !== controladorJugador && !scriptsObjeto.has(n) && !archivos[n].startsWith('// @objeto'))
        .map(n => compilar(n, ['dt', 'objetos', 'personaje', 'teclas', 'estado']));
    } catch (e) { motor.registrar('error', 'Error de sintaxis en ' + e.message); return false; }
    tiempo = 0; cronometros = new Map();
    estado = { vida: ajustes.jugador.vida, puntos: 0, mensaje: '', ganado: false, inicio: null };
    giro = 0; inclinacion = 0.35;
    jugando = true; pausado = false;
    limpiarEntrada(); botones.clear();
    if (ajustes.rendimiento.instancing && ajustes.rendimiento.agruparGeometria) prepararLotes();
    colocarEnInicio();
    for (const o of objetos) if (o.clipInicial) reproducir(o,o.clipInicial,o.clipBucle!==false,o.clipVelocidad??1);
    for (const o of objetos) if (o.activo && o.audio?.alIniciar) sonar(o.audio.clip, o.audio.volumen, o.audio.bucle);
    motor.alEstado(estado);
    return true;
  }
  function parar() {
    if (!jugando) return;
    for (const { lote } of lotes) { lote.removeFromParent(); lote.dispose(); lote.material.dispose(); }
    lotes.length = 0;
    jugando = false; pararSonidos(); motor.pausado = false; teclas.clear(); motor.alParar?.();
    if (document.pointerLockElement) document.exitPointerLock();
    cargar(copia);
  }

  function reaparecer() {
    const i = estado.inicio ?? [ajustes.jugador.inicioX, ajustes.jugador.inicioY, ajustes.jugador.inicioZ];
    estado.vida = ajustes.jugador.vida;
    fisicas.colocar(...i);
  }

  function animar(o, dt, entra) {
    for (const clip of o.anims ?? []) {
      const marcas = o.relojes ??= {};
      if (!(clip.nombre in marcas)) {
        if (clip.inicio === 'jugar' || (clip.inicio === 'tocar' && entra)) marcas[clip.nombre] = 0;
        else continue;
      } else marcas[clip.nombre] += dt;
      const s = marcas[clip.nombre], d = clip.duracion;
      if (clip.modo === 'una' && s - dt > d) continue;
      const v = muestrear(clip, clip.modo === 'bucle' ? s % d : clip.modo === 'vaiven' ? d - Math.abs(s % (2 * d) - d) : Math.min(s, d));
      if (!v) continue;
      // Solo se aplica lo que cambia dentro del clip, para poder combinar varios
      const cambia = k => clip.claves.some(c => String(c[k]) !== String(clip.claves[0][k]));
      let aspecto = false;
      for (const k in v) if (cambia(k)) { o[k] = v[k]; if (['color', 'opacidad', 'luz'].includes(k)) aspecto = true; }
      if (aspecto) aplicarAspecto(o);
      if (o.dinamico) aplicarFisica(o);
    }
  }

  function logica(dt) {
    const p = personaje.position;
    for (let i = 0; i < objetos.length; i++) {
      const o = objetos[i];
      if (!o.activo || esFijo(o) || o.destruido) continue;
      if (o.dinamico && o.y < ajustes.mundo.caidaLimite) { o.destruido = true; continue; }
    if (o.listo === false) continue;
      const c = o.comportamiento, m = o.malla;
      if (c==='ninguno' && !o.tocando && !o.audio?.alTocar && !o.anims?.length &&
          !o.giroX && !o.giroY && !o.giroZ && !o.vaivenX && !o.vaivenY && !o.vaivenZ &&
          !o.generador && !o.vidaUtil) continue;
      const necesitaCerca = c === 'moneda' || c === 'enemigo' || c === 'peligro' || c === 'curacion' || c === 'trampolin' || c === 'acelerador' || c === 'portal' || c === 'teletransporte' || c === 'checkpoint' || c === 'puerta' || c === 'mensaje' || c === 'meta' || o.audio?.alTocar || (o.anims?.length);
      const cerca = necesitaCerca && Math.abs(p.x - o.x) < o.ancho / 2 + 0.5 && Math.abs(p.z - o.z) < o.fondo / 2 + 0.5 && Math.abs(p.y + 1 - o.y) < o.alto / 2 + 1.1;
      const entra = cerca && !o.tocando;
      o.tocando = !!cerca;
      if (c === 'girar' || c === 'moneda') m.rotation.y += dt * o.velocidad;
      if (c === 'flotar') { o.base ??= o.y; o.y = o.base + Math.sin(tiempo * o.velocidad) * 0.5; }
      if (c === 'moneda' && cerca && o.visible) { o.visible = false; m.visible = false; estado.puntos += o.puntos; }
      if (c === 'enemigo') {
        const dx = p.x - o.x, dz = p.z - o.z, d = Math.hypot(dx, dz);
        if (d < o.alcance && d > 0.6) { o.x += dx / d * o.velocidad * dt; o.z += dz / d * o.velocidad * dt; }
      }
      if ((c === 'enemigo' || c === 'peligro') && cerca) estado.vida -= o.dano * dt;
      if (c === 'curacion' && cerca && o.visible) { o.visible = false; m.visible = false; estado.vida = Math.min(ajustes.jugador.vida, estado.vida + o.dano); }
      if (c === 'trampolin' && cerca) fisicas.impulso(o.fuerza);
      if (c === 'acelerador' && cerca && p.y <= o.y + o.alto / 2 + 0.05) fisicas.colocar(p.x + Math.sin(personaje.rotation.y) * o.fuerza * dt, p.y, p.z + Math.cos(personaje.rotation.y) * o.fuerza * dt);
      if (c === 'portal' && cerca) fisicas.colocar(0, 8, 0);
      if (c === 'teletransporte' && entra) {
        const d = api.buscar(o.destino);
        if (d) { fisicas.colocar(d.x, d.y + d.alto / 2 + 0.1, d.z); d.tocando = true; }
      }
      if (c === 'checkpoint' && entra) { estado.inicio = [o.x, o.y + o.alto / 2 + 0.1, o.z]; api.mensaje('Punto de control guardado', 2); }
      if (c === 'puerta' && estado.puntos >= o.requisito) { o.base ??= o.y; o.y = Math.min(o.base + o.alto, o.y + dt * o.velocidad); }
      if (c === 'mensaje' && entra && o.mensaje) api.mensaje(o.mensaje, 4);
      if (c === 'meta' && entra) { estado.ganado = true; sonar('victoria', 0.6); }
      if (entra && o.audio?.alTocar) sonar(o.audio.clip, o.audio.volumen);

      if (o.anims?.length) animar(o, dt, entra);
      if (o.giroX) m.rotation.x += o.giroX * dt;
      if (o.giroY) m.rotation.y += o.giroY * dt;
      if (o.giroZ) m.rotation.z += o.giroZ * dt;
      if (o.vaivenX || o.vaivenY || o.vaivenZ) {
        o.origen ??= [o.x, o.y, o.z];
        const k = Math.sin(tiempo * o.ritmo);
        if (o.vaivenX) o.x = o.origen[0] + o.vaivenX * k;
        if (o.vaivenY) o.y = o.origen[1] + o.vaivenY * k;
        if (o.vaivenZ) o.z = o.origen[2] + o.vaivenZ * k;
      }
      if (o.generador) {
        const g = o.generador, c2 = cronometros.get(o) ?? { t: 0, hijos: [] };
        cronometros.set(o, c2);
        c2.t += dt;
        c2.hijos = c2.hijos.filter(h => presentes.has(h) && !h.destruido);
        if (c2.t >= Math.max(0.1, g.intervalo) && c2.hijos.length < g.maximo) {
          c2.t = 0;
          const h = crear({ nombre: o.nombre + ' (copia)', forma: 'esfera', x: o.x, y: o.y + o.alto / 2 + 0.3, z: o.z,
            ancho: 0.5, alto: 0.5, fondo: 0.5, color: o.color, dinamico: true, vidaUtil: 8 });
          if (h) { fisicas.lanzar(h.id, (Math.random() - 0.5) * g.impulso, g.impulso, (Math.random() - 0.5) * g.impulso); c2.hijos.push(h); }
        }
      }
      if (o.vidaUtil) { o.edad = (o.edad ?? 0) + dt; if (o.edad > o.vidaUtil) o.destruido = true; }
    }
    if (estado.vida <= 0 || p.y < ajustes.mundo.caidaLimite) { sonar('golpe'); reaparecer(); }
  }

  function seguirHijos(antes) {
    let hijos = null;
    const mover = (padre, dx, dy, dz) => {
      if (!hijos) {
        hijos = new Map();
        for (const h of objetos) if (h.padre) (hijos.get(h.padre) ?? hijos.set(h.padre, []).get(h.padre)).push(h);
      }
      const vistos=new Set([padre]), pila=[padre];
      while(pila.length) for (const h of hijos.get(pila.pop().uid) ?? []) if (!vistos.has(h)) {
        vistos.add(h);
        h.x += dx; h.y += dy; h.z += dz;
        if (h.origen) h.origen = [h.origen[0] + dx, h.origen[1] + dy, h.origen[2] + dz];
        pila.push(h);
      }
    };
    // Medir los movimientos propios antes de propagar los de los antepasados.
    const cambios=[];
    for (const [o, x, y, z] of antes)
      if(o.x!==x || o.y!==y || o.z!==z) cambios.push([o,o.x-x,o.y-y,o.z-z]);
    for(const cambio of cambios) mover(...cambio);
  }

  function entradaMando(dt) {
    giro -= eje(2) * 2.4 * dt;
    inclinacion = THREE.MathUtils.clamp(inclinacion + eje(3) * 1.8 * dt * (ajustes.jugador.invertirY?-1:1), 0.05, 1.2);
    return { a: -eje(1), l: eje(0) };
  }

  const _dirTmp = new THREE.Vector3();
  const _padresSet = new Set();
  const _moveIntent = { x: 0, z: 0, velocidad: 0 };
  function simular(dt) {
    const escala = Number(ajustes.mundo?.escalaTiempo);
    dt = Math.min(dt, 0.05) * (Number.isFinite(escala) && escala > 0 ? escala : 1);
    tiempo += dt;
    _padresSet.clear();
    for (const o of objetos) if (o.padre) _padresSet.add(o.padre);
    const antes = [];
    if (_padresSet.size) for (const o of objetos) if (_padresSet.has(o.uid)) antes.push([o, o.x, o.y, o.z]);
    const yo = objetos.find(o => o.tipo === 'jugador');
    if (yo) { const p = personaje.position; yo.x = p.x; yo.y = p.y + 1; yo.z = p.z; yo.malla.position.set(yo.x, yo.y, yo.z); }
    _moveIntent.x = 0; _moveIntent.z = 0; _moveIntent.velocidad = 0;
    logica(dt);
    try {
      for (const s of porObjeto) if (s.o.activo && !s.o.destruido) s.f(s.o, dt, objetos, personaje, teclas, estado, api);
      for (const s of globales) s.f(dt, objetos, personaje, teclas, estado, api);
    } catch (e) { motor.registrar('error', 'Error en un script: ' + e.message); pausado = true; }
    seguirHijos(antes);
    // Limpieza de destruidos en un solo barrido
    for (let i = objetos.length - 1; i >= 0; i--) if (objetos[i].destruido) quitar(objetos[i]);
    for (const o of objetos) if (!esFijo(o) && !o.dinamico && cambioFisico(o)) aplicarFisica(o);
    _dirTmp.set(_moveIntent.x, 0, _moveIntent.z);
    fisicas.paso(_dirTmp.x * _moveIntent.velocidad, _dirTmp.z * _moveIntent.velocidad,
      activa('saltar',yo) || api.pulsada('saltar',yo) ? 1 : 0, dt);
    pulsadas.clear(); soltadas.clear();
    personaje.position.set(fisicas.posX(), fisicas.posY(), fisicas.posZ());
    for (const o of objetos) {
      if (o.activo && o.modelo) animadores.get(o)?.mezcla.update(dt);
      if (!o.dinamico || !o.activo) continue;
      o.x = fisicas.cx(o.id); o.y = fisicas.cy(o.id); o.z = fisicas.cz(o.id);
      o.malla.position.set(o.x, o.y, o.z);
    }
    const balanceo = _moveIntent.velocidad ? Math.sin(paso) * 0.7 : 0;
    piernaI.rotation.x = brazoD.rotation.x = balanceo;
    piernaD.rotation.x = brazoI.rotation.x = -balanceo;
    if (ajustes.efectos.cicloDia) {
      ajustes.efectos.hora = (ajustes.efectos.hora + dt * ajustes.efectos.velocidadDia) % 24;
      horaDelDia(ajustes.efectos.hora, true);
    }
    if (estado.mensaje && tiempo > estado.finMensaje) estado.mensaje = '';
    motor.alEstado(estado);
  }

  // Coloca la cámara de juego detrás del personaje
  function camaraDeJuego() {
    const j = ajustes.jugador, d = j.distancia, p = personaje.position;
    const marcador = objetos.find(o => o.tipo === 'camara');
    const jugadorObjeto = objetos.find(o => o.tipo === 'jugador');
    const altoJugador = (jugadorObjeto?.alto ?? 2) * (j.escala ?? 1);
    const objetivoY = p.y + altoJugador * THREE.MathUtils.clamp(j.alturaMira ?? 0.9, 0.5, 1);
    const destino = new THREE.Vector3(p.x, objetivoY, p.z);
    // Los cambios de posición del marcador actualizan distancia/altura/hombro en
    // aplicarFisica; el seguimiento usa esos valores, no una posición fija.
    const deseada = new THREE.Vector3(p.x + Math.sin(giro) * Math.cos(inclinacion) * d,
      objetivoY + Math.sin(inclinacion) * d, p.z + Math.cos(giro) * Math.cos(inclinacion) * d);
    camara.position.copy(deseada);
    const farDeseado = Math.max(50, +(ajustes.vista?.far ?? 1000));
    if (camara.far !== farDeseado) { camara.far = farDeseado; camara.updateProjectionMatrix(); }
    camara.lookAt(destino);
    camara.translateX(j.hombro);
    // Acerca la cámara a lo largo del segmento de visión ante paredes/objetos sólidos.
    if (!j.primera && marcador?.boxCollider?.activo && marcador.boxCollider.activo !== false) {
      escena.updateMatrixWorld(true);
      const direccion = camara.position.clone().sub(destino);
      const distancia = direccion.length();
      if (distancia > 0.001) {
        direccion.normalize();
        const ray = new THREE.Raycaster(destino, direccion, 0, distancia);
        const solidos = objetos.filter(o => o !== marcador && o.tipo !== 'jugador' && o.solido && o.activo && !o.oculto)
          .map(o => o.malla).filter(Boolean);
        const golpe = ray.intersectObjects(solidos, true).find(h => h.object.visible);
        if (golpe) camara.position.copy(destino).addScaledVector(direccion, Math.max(0.35, golpe.distance - 0.25));
        camara.lookAt(destino);
      }
    }
    if (j.primera) {
      camara.fov = j.fovPrimera ?? ajustes.fov; camara.updateProjectionMatrix();
      camara.position.set(p.x, p.y + (j.alturaOjos ?? 1.75) * j.escala, p.z);
      camara.rotation.set(-inclinacion + 0.35, giro, 0, 'YXZ');
    } else if (camara.fov !== ajustes.fov) { camara.fov = ajustes.fov; camara.updateProjectionMatrix(); }
  }

  let escalaActual = 1, acumulado = 0, muestras = 0, fsr, prInterno=1;
  function ajustarResolucion(escala) {
    escalaActual = escala;
    acumulado = muestras = 0;
    const factor=escaladores[ajustes.graficos.escalador] ?? 1;
    composer.renderToScreen = factor===1;
    const ratio = Math.min(+ajustes.graficos.dprMax || 2, (factor<1?1:(+ajustes.vista.resolucion || 1)) * (window.devicePixelRatio || 1)) * (factor<1?1:escala);
    const interno=ratio*factor*(factor<1?escala:1);
    if (renderer.getPixelRatio() === ratio && prInterno===interno) return;
    prInterno=interno;
    const tam = renderer.getSize(new THREE.Vector2());
    renderer.setPixelRatio(ratio);
    composer.setPixelRatio(interno);
    redimensionar(tam.x, tam.y);
  }
  motor.avanzarTiempo = dt => {
    if (jugando) leerMando();
    if (pausado || !jugando || dt <= 0) return;
    const cfg = ajustes.rendimiento;
    const duracion = Math.min(dt, 0.2);
    const pasos = Math.ceil(duracion * Math.min(3, Math.max(1, +ajustes.mundo.escalaTiempo || 1)) / 0.05);
    for (let i = 0; i < pasos && !pausado; i++) simular(duracion / pasos);
    if (!cfg.calidadAdaptativa) return;
    acumulado += dt; muestras++;
    if (acumulado < 1) return;
    const fps = muestras / acumulado;
    acumulado = muestras = 0;
    const meta = Math.min(cfg.fpsMinimo, cfg.limitarFps ? cfg.fpsObjetivo : 240);
    const nueva = fps < meta * 0.93 ? Math.max(cfg.resolucionMinima, escalaActual - 0.1)
      : fps > meta * 1.15 ? Math.min(1, escalaActual + 0.05) : escalaActual;
    if (nueva !== escalaActual) ajustarResolucion(nueva);
  };

  const ocultados = [];
  motor.mallaRT = cam => {
    if (!cam.isPerspectiveCamera) throw Error('Selecciona una cámara en perspectiva.');
    cam.updateMatrixWorld(true);
    const rt=ajustes.raytracing, piezas=[];
    let caras=0;
    for (const o of objetos) {
      if (esFijo(o) || !o.activo || o.oculto || !o.visible) continue;
      o.malla.updateMatrixWorld(true);
      o.malla.traverseVisible(m=>{
        if (!m.isMesh || m.material.visible===false) return;
        const g=m.geometry, n=g.index?.count ?? g.attributes.position?.count ?? 0;
        const start=g.drawRange.start, fin=Math.min(n,start+g.drawRange.count);
        const cantidad=m.isInstancedMesh?m.count:1;
        if(fin-start<3 || !cantidad) return;
        caras+=Math.floor((fin-start)/3)*cantidad;
        piezas.push({m,g,start,fin,cantidad});
      });
    }
    if (!caras || caras>1e6) throw Error('La vista RTX admite de 1 a 1 000 000 de triángulos. Oculta parte del mapa si es necesario.');
    const datos=new Float32Array(7+11*caras), p=new THREE.Vector3(), vista=new THREE.Matrix4();
    datos.set([caras,rt.muestras,+rt.denoiser,cam.projectionMatrix.elements[5],+rt.sombras,rt.reflejos?rt.rebotes:0,rt.distancia]);
    let pos=7;
    const instancia=new THREE.Matrix4(), tinte=new THREE.Color(), color=new THREE.Color();
    for (const {m,g,start,fin,cantidad} of piezas) for(let k=0;k<cantidad;k++) {
      vista.multiplyMatrices(cam.matrixWorldInverse,m.matrixWorld);
      if(m.isInstancedMesh) {
        m.getMatrixAt(k,instancia);
        vista.multiply(instancia);
        if(m.instanceColor) m.getColorAt(k,tinte);
      }
      for(let i=start;i+2<fin;i+=3) {
        for(let j=0;j<3;j++){
          m.getVertexPosition(g.index?g.index.getX(i+j):i+j,p).applyMatrix4(vista);
          datos[pos++]=p.x; datos[pos++]=p.y; datos[pos++]=p.z+2.5;
        }
        const mat=Array.isArray(m.material)?m.material[g.groups.find(group=>i>=group.start && i<group.start+group.count)?.materialIndex]:m.material;
        datos[pos++]=mat?.color && m.isInstancedMesh && m.instanceColor
          ? color.copy(mat.color).multiply(tinte).getHex() : mat?.color?.getHex() ?? 0xaaaaaa;
        datos[pos++]=Math.min(1,(mat?.metalness??0)+(mat?.clearcoat??0)*0.4)*(1-(mat?.roughness??1));
      }
    }
    return datos;
  };
  function dibujar(cam, reloj, efectos = true) {
    renderer.info.reset();
    if (cielo.visible) cielo.position.copy(cam.position);
    try { renderizar(cam, reloj, efectos); }
    finally {
      motor.descartados = ocultados.length;
      motor.instancias = agrupadas.length;
      for (const m of agrupadas) m.visible = true;
      agrupadas.length = 0;
      for (const { lote } of lotes) lote.visible = false;
      for (const m of ocultados) m.visible = true;
      ocultados.length = 0;
    }
  }
  function renderizar(cam, reloj, efectos) {
    // Mantener la cobertura de sombras cerca del jugador incluso lejos del origen.
    if (sol.castShadow) {
      const radio = sol.shadow.camera.right;
      const centro = jugando && cam === camara ? personaje.position : cam.position;
      const paso = Math.max(1, radio / 4);
      const x = Math.round(centro.x / paso) * paso, z = Math.round(centro.z / paso) * paso;
      const y = Math.round(centro.y / paso) * paso;
      if (focoSolar.position.x !== x || focoSolar.position.y !== y || focoSolar.position.z !== z) {
        focoSolar.position.set(x, y, z);
        renderer.shadowMap.needsUpdate = true;
      }
      sol.position.setLength(2 * radio + 40);
    }
    const sombrasDinamicas = (ajustes.rendimiento?.sombrasDinamicas ?? true);
    const autoSombras = !!jugando && sombrasDinamicas;
    if (renderer.shadowMap.autoUpdate !== autoSombras) renderer.shadowMap.autoUpdate = autoSombras;
    const perf = ajustes.rendimiento || {};
    if (cam?.position) {
      const limite = perf.cullingDistancia ? Math.max(10, +perf.distanciaDibujado || 500) : Infinity;
      const sombraLimite = perf.cullingDistancia ? Math.max(10, +perf.sombrasDistancia || 150) : Infinity;
      for (const o of objetos) {
        if (!o.malla.visible || esFijo(o) || o.forma === 'vacio') continue;
        // Three.js mantiene el frustum culling; este segundo límite evita que
        // mapas enormes acumulen miles de objetos lejanos en el pase.
        const dx = o.x - cam.position.x, dy = o.y - cam.position.y, dz = o.z - cam.position.z;
        const distancia2 = dx * dx + dy * dy + dz * dz;
        const radio = Math.sqrt(o.ancho ** 2 + o.alto ** 2 + o.fondo ** 2) / 2;
        if (distancia2 > (limite + radio) ** 2) {
          ocultados.push(o.malla);
          o.malla.visible = false;
          continue;
        }
        if (o.malla.userData.objeto) {
          const enRangoSombra = distancia2 <= (sombraLimite + radio) ** 2;
          const sombraActiva = !!o.sombra && enRangoSombra;
          if (o.malla.userData._sombraActiva !== sombraActiva) {
            renderer.shadowMap.needsUpdate = true;
            o.malla.userData._sombraActiva = sombraActiva;
            o.malla.traverse(n => {
              if (n.isMesh) { n.castShadow = sombraActiva; n.receiveShadow = sombraActiva; }
            });
          }
        }
      }
    }
    for (const o of objetos) {
      const ud = o.malla.userData;
      const luz = ud.luz;
      if (luz) luz.position.copy(o.malla.position);
      if (ud.particulas) moverParticulas(o, reloj);
      if (ud.rotulo) moverRotulo(o);
    }
    personaje.visible = ajustes.jugador.visible && objetos.some(o => o.tipo === 'jugador' && o.activo && !o.oculto) && !(cam === camara && ajustes.jugador.primera);
    if (granoPass.enabled) granoPass.uniforms.tiempo.value = reloj;
    if (colorPass.enabled) colorPass.uniforms.tiempo.value = reloj;
    const e = ajustes.efectos;
    const post = efectos && (e.bloom || e.ssao || e.dof || ssr.enabled || fxaa.enabled || vineta.enabled || granoPass.enabled || aberracionPass.enabled || colorPass.enabled);
    if (jugando && cam === camara) mostrarLotes();
    if (!post && (composer.renderToScreen || !efectos)) return renderer.render(escena, cam);
    pasoRender.camera = cam;
    ssao.camera = cam; dof.camera = cam; ssr.camera = cam;
    for (const pass of [ssr, ssao]) {
      if (!pass.enabled) continue;
      const u = (pass === ssr ? ssr.ssrMaterial : ssao.ssaoMaterial).uniforms;
      u.cameraNear.value = cam.near;
      u.cameraFar.value = cam.far;
      u.cameraProjectionMatrix.value.copy(cam.projectionMatrix);
      u.cameraInverseProjectionMatrix.value.copy(cam.projectionMatrixInverse);
    }
    composer.render();
    if (!composer.renderToScreen) (fsr ??= crearFSR())(renderer,composer.readBuffer,ajustes.graficos.nitidezFSR);
  }
  function redimensionar(w, h) {
    if (!w || !h) return;
    camara.aspect = w / h; camara.updateProjectionMatrix();
    renderer.setSize(w, h); composer.setSize(w, h);
    const pr = prInterno;
    motor.resolucionInterna = `${Math.floor(w*pr)} × ${Math.floor(h*pr)}`;
    fxaa.material.uniforms['resolution'].value.set(1 / (w * pr), 1 / (h * pr));
    colorPass.uniforms.texel.value.set(1 / (w * pr), 1 / (h * pr));
    // El mapa de sombras solo se actualiza cuando la escena cambia (lo activa el editor)
    renderer.shadowMap.autoUpdate = false;
    renderer.shadowMap.needsUpdate = true;
  }

  motor.objetoCercano = () => {
    const p = personaje.position;
    let cercano = null, mejor = Infinity;
    for (const o of objetos) {
      if (!o.interaccion || !o.activo || o.oculto || !o.visible || o.destruido) continue;
      const d = Math.hypot(Math.max(0, Math.abs(o.x-p.x)-o.ancho/2),
        Math.max(0, Math.abs(o.y-p.y-1)-o.alto/2), Math.max(0, Math.abs(o.z-p.z)-o.fondo/2));
      if (d <= (+o.interaccion.distancia || 2.5) && d < mejor) { mejor = d; cercano = o; }
    }
    return cercano;
  };
  const escribiendo = e => ['INPUT', 'SELECT', 'TEXTAREA'].includes(e.target.tagName);
  addEventListener('keydown', e => {
    if (!jugando || pausado || escribiendo(e) || e.ctrlKey || e.metaKey) return;
    if (['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'].includes(e.code)) e.preventDefault();
    teclas.add(e.code);
    if (e.repeat || pausado) return;
    pulsadas.add(e.code);
    ejecutarEntrada(e.code);
  });
  function ejecutarEntrada(codigo) {
    const yo = objetos.find(o=>o.tipo==='jugador');
    const es = n => vinculo(n,yo).includes(codigo);
    if (es('saltar')) sonar('salto', 0.2);
    const p = personaje.position, x = Math.sin(personaje.rotation.y), z = Math.cos(personaje.rotation.y);
    if (es('disparar') && ajustes.jugador.disparo) {
      const b = crear({ nombre: 'Bala', forma: 'esfera', x: p.x + x, y: p.y + 1.3, z: p.z + z, ancho: 0.4, alto: 0.4, fondo: 0.4,
        dinamico: true, color: '#ffcc33', masa: 0.5, vidaUtil: 6 });
      if (b) { fisicas.lanzar(b.id, x * 18, 3, z * 18); sonar('laser', 0.3); }
    }
    const cercano = motor.objetoCercano();
    if (cercano && motor.uso(cercano).includes(codigo)) motor.alInteraccion(cercano.interaccion, cercano);
    for (const o of objetos) {
      if (!o.anims?.length || !motor.uso(o).includes(codigo)) continue;
      if (Math.hypot(Math.max(0, Math.abs(o.x - p.x) - o.ancho / 2), Math.max(0, Math.abs(o.z - p.z) - o.fondo / 2)) > 1.5) continue;
      for (const clip of o.anims ?? []) if (clip.inicio === 'usar') (o.relojes ??= {})[clip.nombre] = 0;
    }
    if (es('empujar') && ajustes.jugador.empuje) for (const o of objetos)
      if (o.dinamico && Math.hypot(o.x - p.x, o.z - p.z) < 5) fisicas.lanzar(o.id, x * 12, 8, z * 12);
  }
  motor.uso = o => o?.acciones?.usar ?? vinculo('usar',objetos.find(o=>o.tipo==='jugador'));
  addEventListener('keyup', e => { if (teclas.delete(e.code)) soltadas.add(e.code); });
  addEventListener('blur', limpiarEntrada);
  addEventListener('mousemove', e => {
    if (!jugando || pausado || (e.target !== renderer.domElement && !document.pointerLockElement)) return;
    if (!document.pointerLockElement && e.buttons !== 1) return;
    const sens = ajustes.jugador.sensibilidad ?? 0.005;
    const inv = ajustes.jugador.invertirY ? -1 : 1;
    giro -= e.movementX * sens;
    inclinacion = THREE.MathUtils.clamp(inclinacion + e.movementY * sens * inv, 0.05, 1.2);
  });
  renderer.domElement.addEventListener('wheel', e => {
    if (jugando && !pausado) {
      const min = ajustes.jugador.zoomMin ?? 2, max = ajustes.jugador.zoomMax ?? 30;
      ajustes.jugador.distancia = THREE.MathUtils.clamp(ajustes.jugador.distancia + Math.sign(e.deltaY) * 0.5, min, max);
    }
  }, { passive: true });

  Object.assign(motor, { crear, quitar, cambiarForma, aplicarFisica, aplicarAspecto, aplicarAjustes, montarParticulas,
    montarRotulo, importarPiezas, asegurarBase, esFijo, serializar, cargar, jugar, parar, simular, camaraDeJuego, dibujar, redimensionar, horaDelDia });
  aplicarAjustes();
  return motor;
}

export const textoHud = e => `Vida ${Math.ceil(e.vida)}   Puntos ${e.puntos}${e.ganado ? '   Nivel completado' : ''}${e.mensaje ? '\n' + e.mensaje : ''}`;

export function interfazJuego(motor, salir) {
  const estilo = document.createElement('style');
  estilo.textContent = `
    #glados-pausa,#glados-dialogo{position:fixed;z-index:1000;inset:0;display:grid;place-items:center;background:rgba(5,8,15,.78);font:16px system-ui;color:#fff}
    #glados-pausa[hidden],#glados-dialogo[hidden]{display:none}
    #glados-pausa .panel{display:block;width:min(560px,90vw);max-height:80vh;overflow:auto;background:#18202b;border:1px solid #53677e;border-radius:12px;padding:22px;box-shadow:0 20px 70px #000b}
    #glados-pausa button[aria-pressed=true],#pause-continuar{background:#345e86}
    #glados-pausa input{accent-color:#7ed7ff;min-width:0}
    #glados-dialogo .texto{white-space:pre-wrap;overflow:auto;max-height:40vh;overflow-wrap:anywhere}
    #glados-leer{position:absolute;bottom:12%;left:50%;transform:translateX(-50%);background:#101622eb;color:white;padding:9px 16px;border-radius:6px;pointer-events:none;font:15px system-ui}
    #glados-pausa h1{margin:0 0 16px;font-size:26px} #glados-pausa nav{display:flex;gap:6px;margin-bottom:14px;flex-wrap:wrap}
    #glados-pausa button,#glados-pausa select,#glados-pausa input{font:inherit;padding:8px;border-radius:5px;border:1px solid #5b6d80;background:#253244;color:#fff}
    #glados-pausa button{cursor:pointer} #glados-pausa button:hover{background:#36516c}
    #glados-pausa .fila{display:grid;grid-template-columns:1fr 1fr;gap:10px;align-items:center;margin:10px 0}
    #glados-pausa .acciones{display:flex;justify-content:flex-end;gap:8px;margin-top:18px}
    #glados-dialogo{inset:auto 0 0;background:linear-gradient(transparent,rgba(0,0,0,.9));display:flex;align-items:flex-end;justify-content:center;padding:0 7vw 7vh;pointer-events:none}
    #glados-dialogo .caja{pointer-events:auto;width:min(900px,92vw);background:rgba(13,17,25,.95);border:1px solid #71859d;border-radius:10px;padding:18px 22px}
    #glados-dialogo .nombre{color:#7ed7ff;font-weight:700;margin-bottom:8px} #glados-dialogo .texto{min-height:48px;line-height:1.55}
    #glados-dialogo .continuar{text-align:right;color:#9eb2c7;font-size:12px;margin-top:10px}
  `;
  document.head.append(estilo);
  const pausa = document.createElement('div');
  pausa.id = 'glados-pausa'; pausa.hidden = true;
  pausa.innerHTML = `<div class="panel"><h1>Juego pausado</h1><nav>
    <button data-tab="graficos">Gráficos</button><button data-tab="audio">Audio</button><button data-tab="controles">Controles</button>
  </nav><section data-panel="graficos"><div class="fila"><label>Calidad</label><select id="pause-calidad"><option>Bajo</option><option>Medio</option><option>Alto</option><option>Ultra</option></select></div>
    <div class="fila"><label>Resolución interna</label><input id="pause-resolucion" type="range" min=".5" max="2" step=".05"></div>
    <div class="fila"><label>Bloom</label><input id="pause-bloom" type="checkbox"></div>
    <div class="fila"><label>SSR</label><input id="pause-ssr" type="checkbox"></div></section>
  <section data-panel="audio" hidden><div class="fila"><label>Volumen general</label><input id="pause-maestro" type="range" min="0" max="1" step=".01"></div>
    <div class="fila"><label>Música</label><input id="pause-musica" type="range" min="0" max="1" step=".01"></div>
    <div class="fila"><label>Efectos</label><input id="pause-efectos" type="range" min="0" max="1" step=".01"></div></section>
  <section data-panel="controles" hidden><p id="asignaciones"></p></section>
  <div class="acciones"><button id="pause-salir">Reiniciar juego</button><button id="pause-continuar">Continuar</button></div></div>`;
  document.body.append(pausa);
  const dialogo = document.createElement('div');
  dialogo.id = 'glados-dialogo'; dialogo.hidden = true;
  dialogo.innerHTML = '<div class="caja"><div class="nombre"></div><div class="texto"></div><div class="continuar">E / Enter para continuar</div></div>';
  const aviso = document.createElement('div');
  aviso.id = 'glados-leer'; aviso.hidden = true;
  motor.renderer.domElement.parentElement.append(aviso);
  document.body.append(dialogo);
  const actualizarAviso = () => {
    const o = motor.jugando && !motor.pausado && motor.objetoCercano();
    aviso.hidden = !o;
    if (o) {
      const texto = `${etiquetaUso(o)} · Leer ${o.interaccion.nombre || o.nombre}`;
      if (aviso.textContent !== texto) aviso.textContent = texto;
    }
  };
  motor.actualizarAviso = actualizarAviso;
  const pausarMenu = visible => {
    pausa.hidden = !visible; motor.pausado = visible;
    if (visible) { document.exitPointerLock?.(); pausa.querySelector('#pause-continuar').focus(); }
    actualizarAviso();
  };
  const opciones = [];
  const selectorFSR=document.createElement('select');
  for (const n of Object.keys(escaladores)) selectorFSR.add(new Option(n,n));
  const filaFSR=document.createElement('label');
  filaFSR.className='fila'; filaFSR.append('Escalado',selectorFSR);
  pausa.querySelector('[data-panel="graficos"]').prepend(filaFSR);
  const mostrarEscala=()=>{
    selectorFSR.value=motor.ajustes.graficos.escalador;
    pausa.querySelector('#pause-resolucion').disabled=selectorFSR.value!=='Manual';
  };
  opciones.push(mostrarEscala);
  selectorFSR.onchange=()=>{motor.ajustes.graficos.escalador=selectorFSR.value; mostrarEscala(); motor.aplicarAjustes();};
  function opcion(tab, etiqueta, seccion, clave, min, max, step) {
    const fila = document.createElement('label'), control = document.createElement('input');
    fila.className = 'fila';
    const flag = min === undefined;
    if (flag) control.type = 'checkbox';
    else Object.assign(control, { type: 'range', min, max, step });
    const texto = document.createElement('span');
    const actualizar = () => {
      const v = motor.ajustes[seccion][clave];
      control[flag ? 'checked' : 'value'] = v;
      texto.textContent = etiqueta + (flag ? '' : ` · ${v}`);
    };
    control.oninput = () => {
      motor.ajustes[seccion][clave] = flag ? control.checked : +control.value;
      actualizar();
      motor.aplicarAjustes();
    };
    opciones.push(actualizar);
    fila.append(texto, control);
    pausa.querySelector(`[data-panel="${tab}"]`).append(fila);
  }
  opcion('graficos','Sombras','vista','sombras');
  opcion('graficos','Nitidez FSR','graficos','nitidezFSR',0,1,0.05);
  opcion('graficos','Oclusión ambiental','efectos','ssao');
  opcion('graficos','Antialiasing FXAA','efectos','fxaa');
  opcion('graficos','Exposición','vista','exposicion',0.1,1.5,0.05);
  opcion('graficos','Limitar FPS','rendimiento','limitarFps');
  opcion('graficos','FPS objetivo','rendimiento','fpsObjetivo',15,240,1);
  opcion('graficos','Resolución adaptativa','rendimiento','calidadAdaptativa');
  opcion('graficos','Mostrar FPS','depuracion','mostrarFps');
  opcion('audio','Silencio','audio','silencio');
  opcion('controles','Sensibilidad','jugador','sensibilidad',0.001,0.02,0.001);
  opcion('controles','Invertir eje Y','jugador','invertirY');
  opcion('controles','Primera persona','jugador','primera');
  opcion('controles','FOV primera persona','jugador','fovPrimera',40,120,1);
  opcion('controles','Mostrar HUD','jugabilidad','mostrarHud');
  const etiquetaUso = o => motor.uso(o).map((v,i)=>i ? (v>=0?'B'+v:'') : v.replace(/^Key/,'')).filter(Boolean).join(' / ');
  const actualizarMenu = () => {
    pausa.querySelector('#asignaciones').textContent = Object.entries(motor.ajustes.entrada.acciones)
      .map(([n,[k,b]])=>`${n}: ${k || '—'}${b>=0?' / B'+b:''}`).join(' · ');
    const a = motor.ajustes;
    opciones.forEach(f => f());
    pausa.querySelector('#pause-calidad').value = a.rendimiento.modoCalidad;
    pausa.querySelector('#pause-resolucion').value = a.vista.resolucion;
    pausa.querySelector('#pause-bloom').checked = !!a.efectos.bloom;
    pausa.querySelector('#pause-ssr').checked = !!a.reflejos.ssr || (a.raytracing.previewSSR && a.raytracing.habilitado && a.raytracing.reflejos && a.raytracing.backend !== 'Raster fallback');
    pausa.querySelector('#pause-maestro').value = a.audio.maestro;
    pausa.querySelector('#pause-musica').value = a.audio.musica;
    pausa.querySelector('#pause-efectos').value = a.audio.efectos;
  };
  const enlazar = (sel, aplicar) => pausa.querySelector(sel).addEventListener('input', e => { aplicar(e.target); motor.aplicarAjustes(); });
  enlazar('#pause-calidad', e => { perfilGrafico(motor.ajustes, e.value); actualizarMenu(); });
  enlazar('#pause-resolucion', e => motor.ajustes.vista.resolucion = +e.value);
  enlazar('#pause-bloom', e => motor.ajustes.efectos.bloom = e.checked);
  enlazar('#pause-ssr', e => { motor.ajustes.raytracing.previewSSR = false; motor.ajustes.reflejos.ssr = e.checked; });
  enlazar('#pause-maestro', e => motor.ajustes.audio.maestro = +e.value);
  enlazar('#pause-musica', e => motor.ajustes.audio.musica = +e.value);
  enlazar('#pause-efectos', e => motor.ajustes.audio.efectos = +e.value);
  pausa.querySelectorAll('[data-tab]').forEach(b => b.onclick = () => {
    pausa.querySelectorAll('[data-tab]').forEach(t => t.setAttribute('aria-pressed', t === b));
    pausa.querySelectorAll('[data-panel]').forEach(p => p.hidden = p.dataset.panel !== b.dataset.tab);
  });
  pausa.querySelector('#pause-continuar').onclick = () => pausarMenu(false);
  pausa.querySelector('[data-tab]').click();
  if (salir) pausa.querySelector('#pause-salir').textContent = 'Volver al editor';
  pausa.querySelector('#pause-salir').onclick = salir || (() => location.reload());
  const alternarPausa = () => { actualizarMenu(); pausarMenu(pausa.hidden); };
  addEventListener('keydown', e => {
    if (e.code !== 'Escape' || !motor.jugando) return;
    e.preventDefault(); e.stopImmediatePropagation();
    if (e.repeat) return;
    if (dialogoActivo) { dialogoPos = dialogoTexto.length; cerrarDialogo(); }
    else alternarPausa();
  }, true);
  let dialogoActivo = false, dialogoTexto = '', dialogoPos = 0, dialogoTimer = 0, usoDialogo=[];
  motor.alInteraccion = (cfg, objeto) => {
    if (dialogoActivo) { dialogoPos = dialogoTexto.length; return; }
    motor.pausado = true; aviso.hidden = true;
    usoDialogo=motor.uso(objeto);
    dialogo.querySelector('.continuar').textContent = etiquetaUso(objeto) + ' / Enter para continuar';
    dialogoActivo = true; dialogoTexto = String(cfg.mensaje ?? cfg.texto ?? objeto.nombre);
    dialogoPos = 0; dialogo.querySelector('.nombre').textContent = cfg.nombre ?? objeto.nombre;
    dialogo.hidden = false;
    const escribir = () => {
      dialogo.querySelector('.texto').textContent = dialogoTexto.slice(0, dialogoPos);
      if (dialogoPos < dialogoTexto.length) dialogoTimer = setTimeout(() => { dialogoPos++; escribir(); }, 24);
    };
    clearTimeout(dialogoTimer); escribir();
  };
  const cerrarDialogo = () => {
    clearTimeout(dialogoTimer);
    if (dialogoPos < dialogoTexto.length) {
      dialogoPos = dialogoTexto.length;
      dialogo.querySelector('.texto').textContent = dialogoTexto;
      return;
    }
    dialogoActivo = false; dialogo.hidden = true; motor.pausado = false;
  };
  addEventListener('keydown', e => {
    if (!dialogoActivo || ![usoDialogo[0],'Enter'].includes(e.code)) return;
    e.preventDefault(); e.stopImmediatePropagation();
    if (!e.repeat) cerrarDialogo();
  }, true);
  motor.alBoton = i => {
    if (dialogoActivo && (i === usoDialogo[1] || i === 0)) { cerrarDialogo(); return true; }
    if (!dialogoActivo && i === 9) { alternarPausa(); return true; }
    return false;
  };
  motor.alParar = () => {
    clearTimeout(dialogoTimer);
    dialogoActivo = false;
    aviso.hidden = dialogo.hidden = pausa.hidden = true;
  };
}

export async function arrancarJugador() {
  const motor = await crearMotor(document.body);
  interfazJuego(motor);
  const hud = document.createElement('pre');
  hud.style.cssText = 'position:fixed;left:12px;top:8px;margin:0;color:#fff;font:600 16px sans-serif;text-shadow:0 1px 3px #000;pointer-events:none';
  document.body.append(hud);
  addEventListener('resize', () => motor.redimensionar(innerWidth, innerHeight));
  motor.cargar(document.getElementById('datos').textContent);
  motor.redimensionar(innerWidth, innerHeight);
  motor.rejilla.visible = false;
  await motor.listo();
  if (!motor.jugar()) { hud.textContent = 'No se pudo iniciar el juego. Revisa los scripts.'; return; }
  const medir = crearReloj();
  let fpsReal = 0, fpsMarca = performance.now(), fpsFrames = 0;
  motor.renderer.setAnimationLoop(ahora => {
    const cfg = motor.ajustes?.rendimiento || {};
    const dep = motor.ajustes?.depuracion || {};
    const dt = medir(ahora, cfg, (cfg.pausaSegundoPlano || dep.pausaAlPerderFoco) && document.hidden);
    if (dt === null) return;
    motor.avanzarTiempo(dt);
    motor.actualizarAviso();
    motor.rejilla.visible = false;
    motor.camaraDeJuego();
    motor.dibujar(motor.camara, motor.tiempo);
    fpsFrames++;
    if (ahora - fpsMarca >= 500) {
      fpsReal = fpsFrames * 1000 / (ahora - fpsMarca);
      fpsFrames = 0; fpsMarca = ahora;
    }
    const texto = (motor.ajustes.jugabilidad.mostrarHud ? textoHud(motor.estado) : '') +
      (dep.mostrarFps ? `\nFPS ${fpsReal.toFixed(0)}` : '');
    if (hud.textContent !== texto) hud.textContent = texto;
  });
}
