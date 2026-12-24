const { app, BrowserWindow, ipcMain, dialog, shell, safeStorage } = require('electron');
const fs = require('fs'), path = require('path'), net = require('net'), { spawn } = require('child_process');
const esImagen = n => /\.(png|jpe?g|gif|webp|svg)$/i.test(n);
const esTexto = n => /\.(js|txt|json|obj|gltf)$/i.test(n);
const modoJuego = process.argv.includes('--game');
let carpeta, cache = {};
let vulkanProcess = null, vulkanSocket = null, vulkanSocketPath = '';

function raiz() { return path.join(app.getPath('documents'), 'MiMotor'); }
function usar(dir) {
  carpeta = dir; cache = {};
  fs.mkdirSync(carpeta, { recursive: true });
  fs.writeFileSync(path.join(app.getPath('userData'), 'ultimo.txt'), carpeta);
}
// Ningún nombre puede salirse de la carpeta del proyecto
function dentro(n) {
  const r = path.resolve(carpeta, n);
  if (!r.startsWith(carpeta + path.sep)) throw new Error('Ruta no válida: ' + n);
  return r;
}
async function leer(dir, avisar, pre = '', sal = {}) {
  const entradas = fs.readdirSync(dir, { withFileTypes: true });
  for (const [i, e] of entradas.entries()) {
    avisar(i / entradas.length);
    await new Promise(setImmediate);
    const n = pre + e.name, r = path.join(dir, e.name);
    if (e.isDirectory()) { sal[n + '/'] = ''; await leer(r, avisar, n + '/', sal); }
    else if (n === 'proyecto.json') continue;
    else if (esImagen(n)) {
      const t = path.extname(n).slice(1).toLowerCase().replace('jpg', 'jpeg').replace('svg', 'svg+xml');
      sal[n] = `data:image/${t};base64,` + fs.readFileSync(r).toString('base64');
    } else if (/\.(mp3|wav|ogg|m4a)$/i.test(n)) {
      const t = path.extname(n).slice(1).toLowerCase().replace('mp3', 'mpeg').replace('m4a', 'mp4');
      sal[n] = `data:audio/${t};base64,` + fs.readFileSync(r).toString('base64');
    } else if (/\.(glb|fbx|stl)$/i.test(n)) sal[n] = 'data:application/octet-stream;base64,' + fs.readFileSync(r).toString('base64');
    else if (esTexto(n)) sal[n] = fs.readFileSync(r, 'utf8');
  }
  return sal;
}

ipcMain.handle('abrir', async ev => {
  const f = path.join(carpeta, 'proyecto.json');
  const escena = fs.existsSync(f) ? fs.readFileSync(f, 'utf8') : null;
  cache = await leer(carpeta, f => ev.sender.send('progreso', 'Leyendo el proyecto', f));
  return { carpeta, escena, archivos: cache };
});
ipcMain.handle('guardar', async (e, escena, archivos, nombres) => {
  // Solo se borra lo que el motor conocía y se ha quitado dentro de él
  for (const n of Object.keys(cache).filter(n => !nombres.includes(n)).sort().reverse()) {
    try { n.endsWith('/') ? fs.rmdirSync(dentro(n)) : fs.unlinkSync(dentro(n)); } catch {}
  }
  for (const [i, [n, t]] of Object.entries(archivos).entries()) {
    e.sender.send('progreso', 'Guardando ' + n, i / Object.keys(archivos).length);
    await new Promise(setImmediate);
    if (n.endsWith('/')) { fs.mkdirSync(dentro(n), { recursive: true }); continue; }
    fs.mkdirSync(path.dirname(dentro(n)), { recursive: true });
    fs.writeFileSync(dentro(n), t.startsWith('data:') ? Buffer.from(t.split(',')[1], 'base64') : t);
  }
  cache = Object.fromEntries(nombres.map(n => [n, '']));
  e.sender.send('progreso', '', 1);
  fs.writeFileSync(path.join(carpeta, 'proyecto.json'), escena);
});
ipcMain.handle('nuevo', (e, nombre) => {
  const d = path.join(raiz(), nombre.replace(/[^\p{L}\p{N} _-]/gu, '').trim() || 'Proyecto');
  if (fs.existsSync(path.join(d, 'proyecto.json'))) throw new Error('Ya existe un proyecto con ese nombre');
  usar(d);
});
// Proyectos de Documentos/MiMotor y el último abierto, aunque esté fuera
function listar() {
  const dirs = new Set(carpeta ? [carpeta] : []);
  try { for (const n of fs.readdirSync(raiz())) dirs.add(path.join(raiz(), n)); } catch {}
  return [...dirs].flatMap(ruta => {
    try {
      const f = path.join(ruta, 'proyecto.json');
      return [{ ruta, nombre: path.basename(ruta), fecha: fs.statSync(f).mtimeMs, objetos: JSON.parse(fs.readFileSync(f, 'utf8')).objetos.length }];
    } catch { return []; }
  }).sort((a, b) => b.fecha - a.fecha);
}
ipcMain.handle('listar', listar);
ipcMain.handle('usar', (e, ruta) => { if (!listar().some(p => p.ruta === ruta)) throw new Error('Ese proyecto ya no está'); usar(ruta); });
ipcMain.handle('elegir', async () => {
  const r = await dialog.showOpenDialog({ defaultPath: raiz(), properties: ['openDirectory', 'createDirectory'] });
  if (r.canceled) return false;
  const d = r.filePaths[0];
  if (!fs.existsSync(path.join(d, 'proyecto.json')) && fs.readdirSync(d).length) {
    dialog.showErrorBox('No es un proyecto', 'Elige una carpeta vacía o que tenga un proyecto.json');
    return false;
  }
  usar(d); return true;
});
ipcMain.handle('ver', () => shell.openPath(carpeta));
// Código del motor para incluirlo en los juegos exportados
ipcMain.handle('motor', () => ({
  runtime: fs.readFileSync(path.join(__dirname, 'runtime.js'), 'utf8'),
  wasm: fs.readFileSync(path.join(__dirname, 'wasm.js'), 'utf8')
}));
ipcMain.handle('exportar-steam-linux', async (e, html, nombre = 'MiJuego') => {
  const elegido = await dialog.showOpenDialog({ title: 'Carpeta para el build de Steam', properties: ['openDirectory', 'createDirectory'] });
  if (elegido.canceled || !elegido.filePaths[0]) return null;
  const limpio = String(nombre).replace(/[^\p{L}\p{N} _-]/gu, '').trim() || 'MiJuego';
  const destino = path.join(elegido.filePaths[0], `${limpio}_Steam`);
  const origen = path.dirname(process.resourcesPath);
  const relativo = path.relative(origen, destino);
  if (relativo && !relativo.startsWith('..' + path.sep) && relativo !== '..') {
    throw new Error('El destino no puede estar dentro de la instalación de Glados.');
  }
  fs.rmSync(destino, { recursive: true, force: true });
  fs.cpSync(origen, destino, { recursive: true });
  const appDir = path.join(destino, 'resources', 'app');
  fs.writeFileSync(path.join(appDir, 'game.html'), html, 'utf8');
  fs.writeFileSync(path.join(destino, 'steam_appid.txt'), '0\n');
  fs.writeFileSync(path.join(destino, 'README_STEAM.txt'),
    'Build Linux generado por Glados.\n\n' +
    '1. Sustituye 0 en steam_appid.txt por el App ID de Steam.\n' +
    '2. Sube esta carpeta como depot Linux mediante SteamPipe.\n' +
    '3. Ejecuta ./run-game.sh para probarlo localmente.\n');
  const launcher = '#!/bin/sh\ncd "$(dirname "$0")"\nexec ./Glados --game "$@"\n';
  fs.writeFileSync(path.join(destino, 'run-game.sh'), launcher, { mode: 0o755 });
  try { fs.chmodSync(path.join(destino, 'Glados'), 0o755); } catch {}
  return destino;
});

function localizarVulkan() {
  const candidatos = [
    process.env.GLADOS_VULKAN_BIN,
    path.join(__dirname, 'native', 'glados_vkrt'),
    path.join(process.cwd(), 'native', 'vulkan_rt', 'build', 'glados_vkrt')
  ].filter(Boolean);
  return candidatos.find(fs.existsSync) || null;
}
function iniciarVulkan() {
  if (vulkanProcess && !vulkanProcess.killed) return true;
  const binario = localizarVulkan();
  if (!binario) return false;
  vulkanSocketPath = path.join(app.getPath('userData'), 'glados-vulkan.sock');
  try { fs.unlinkSync(vulkanSocketPath); } catch {}
  const shaderDir = path.join(path.dirname(binario), 'shaders');
  vulkanProcess = spawn(binario, [vulkanSocketPath], {
    stdio: ['ignore', 'pipe', 'pipe'],
    env: { ...process.env, GLADOS_SHADER_DIR: shaderDir }
  });
  vulkanProcess.stdout.on('data', b => console.log('[Vulkan RT]', b.toString().trim()));
  vulkanProcess.stderr.on('data', b => console.error('[Vulkan RT]', b.toString().trim()));
  vulkanProcess.on('exit', () => { vulkanProcess = null; vulkanSocket = null; });
  return true;
}
function enviarEscenaVulkan(escena) {
  if (!iniciarVulkan()) return false;
  const enviar = () => {
    const socket = net.createConnection(vulkanSocketPath);
    socket.on('error', () => {});
    socket.end(typeof escena === 'string' ? escena : JSON.stringify(escena));
  };
  if (fs.existsSync(vulkanSocketPath)) enviar();
  else setTimeout(enviar, 250);
  return true;
}
ipcMain.handle('vulkan-iniciar', () => iniciarVulkan());
const dlssLocal=()=>path.join(app.getPath('home'),'.local/share/glados/dlss/glados_vkrt');
const fsrBin=path.join(__dirname,'native','glados_fsr');
const modosRT=new Map([['Nativa',null],['75 %','--scale-75'],['50 %','--scale-50'],
  ['FSR 3.1 · Calidad','--fsr-quality'],['FSR 3.1 · Equilibrado','--fsr-balanced'],['FSR 3.1 · Rendimiento','--fsr-performance'],
  ['DLSS · Calidad','--dlss-quality'],['DLSS · Equilibrado','--dlss-balanced'],['DLSS · Rendimiento','--dlss-performance']]);
ipcMain.handle('vulkan-malla', async (event, datos, modo='Nativa') => {
  if (!modosRT.has(modo)) throw Error('Escala de Vulkan no válida.');
  const dlss=modo.startsWith('DLSS');
  if(dlss && !fs.existsSync(dlssLocal())) throw Error('Falta el módulo local DLSS. Selecciona Nativa en Iluminación.');
  const binario=dlss?dlssLocal():modo.startsWith('FSR')?fsrBin:localizarVulkan();
  if (!binario) throw Error('No se encontró el ejecutable Vulkan.');
  if (vulkanProcess) throw Error('Cierra la vista Vulkan anterior con Esc.');
  if (!(datos instanceof Float32Array) || datos.length<18 || datos.length>11000007 || datos.length!==7+datos[0]*11)
    throw Error('Malla no válida.');
  return new Promise((resolve,reject)=>{
    const p=vulkanProcess=spawn(binario,['--mesh',modosRT.get(modo)].filter(Boolean),{env:{...process.env,GLADOS_SHADER_DIR:path.join(path.dirname(binario),'shaders')}});
    let log='';
    const timer=setTimeout(()=>{p.kill();reject(Error('Tiempo agotado al inicializar Vulkan.'));},45000);
    p.stderr.on('data',d=>{log=(log+d).slice(-2000);});
    p.stdout.on('data',d=>{if(d.toString().includes('READY')) {clearTimeout(timer);resolve(`${log.match(/Glados Vulkan RT GPU: (.+)/)?.[1] || 'Vulkan KHR'} · ${modo}`);}});
    p.on('error',reject);
    p.on('close',()=>{clearTimeout(timer); if(vulkanProcess===p)vulkanProcess=null; reject(Error(log || 'No se pudo iniciar Vulkan'));});
    p.stdin.on('error',()=>{});
    p.stdin.end(Buffer.from(datos.buffer,datos.byteOffset,datos.byteLength));
  });
});
ipcMain.handle('vulkan-escena', (e, escena) => enviarEscenaVulkan(escena));
ipcMain.handle('vulkan-estado', () => ({
  escalas:[...modosRT.keys()].filter(m=>m.startsWith('DLSS')?fs.existsSync(dlssLocal()):!m.startsWith('FSR') || fs.existsSync(fsrBin)),
  activo: !!(vulkanProcess && !vulkanProcess.killed), binario: localizarVulkan(), socket: vulkanSocketPath
}));

// La clave vive en la carpeta de usuario, nunca en el proyecto ni en el juego exportado
const ficheroClave = () => path.join(app.getPath('userData'), 'clave-ia');
ipcMain.handle('ia-clave', (e, k) => fs.writeFileSync(ficheroClave(),
  safeStorage.isEncryptionAvailable() ? safeStorage.encryptString(k) : k, { mode: 0o600 }));
ipcMain.handle('ia-preguntar', async (e, system, messages) => {
  if (!fs.existsSync(ficheroClave())) throw new Error('Falta la clave: pulsa "Clave API".');
  const b = fs.readFileSync(ficheroClave());
  const clave = safeStorage.isEncryptionAvailable() ? safeStorage.decryptString(b) : b.toString();
  const r = await fetch('https://api.anthropic.com/v1/messages', { method: 'POST',
    headers: { 'content-type': 'application/json', 'x-api-key': clave, 'anthropic-version': '2023-06-01' },
    body: JSON.stringify({ model: 'claude-sonnet-5-6', max_tokens: 8000, system, messages }) });
  const d = await r.json();
  if (!r.ok) throw new Error('La API respondió: ' + (d.error?.message ?? r.status));
  return d.content.filter(c => c.type === 'text').map(c => c.text).join('');
});

app.whenReady().then(() => {
  let ultimo;
  try { ultimo = fs.readFileSync(path.join(app.getPath('userData'), 'ultimo.txt'), 'utf8'); } catch {}
  usar(ultimo && fs.existsSync(ultimo) ? ultimo : path.join(raiz(), 'MiProyecto'));
  const v = new BrowserWindow({ width: 1500, height: 900, minWidth: 1000, minHeight: 640, autoHideMenuBar: true, title: 'Glados', icon: path.join(__dirname, 'icono.png'),
    webPreferences: { preload: path.join(__dirname, 'preload.js') } });
  v.loadFile(path.join(__dirname, modoJuego ? 'game.html' : 'index.html'));
});
app.on('window-all-closed', () => app.quit());
app.on('will-quit', () => { if (vulkanProcess && !vulkanProcess.killed) vulkanProcess.kill(); });
