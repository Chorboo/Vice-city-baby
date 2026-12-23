const { app, BrowserWindow, ipcMain, dialog, shell, safeStorage } = require('electron');
const fs = require('fs'), path = require('path');
const esImagen = n => /\.(png|jpe?g|gif|webp|svg)$/i.test(n);
const esTexto = n => /\.(js|txt|json|obj|gltf)$/i.test(n);
let carpeta, cache = {};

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
function leer(dir, pre = '', sal = {}) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const n = pre + e.name, r = path.join(dir, e.name);
    if (e.isDirectory()) { sal[n + '/'] = ''; leer(r, n + '/', sal); }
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

ipcMain.handle('abrir', () => {
  const f = path.join(carpeta, 'proyecto.json');
  const escena = fs.existsSync(f) ? fs.readFileSync(f, 'utf8') : null;
  cache = leer(carpeta);
  return { carpeta, escena, archivos: cache };
});
ipcMain.handle('guardar', (e, escena, archivos) => {
  // Solo se borra lo que el motor conocía y se ha quitado dentro de él
  for (const n of Object.keys(cache).filter(n => !(n in archivos)).sort().reverse()) {
    try { n.endsWith('/') ? fs.rmdirSync(dentro(n)) : fs.unlinkSync(dentro(n)); } catch {}
  }
  for (const [n, t] of Object.entries(archivos)) {
    if (cache[n] === t) continue;
    if (n.endsWith('/')) { fs.mkdirSync(dentro(n), { recursive: true }); continue; }
    fs.mkdirSync(path.dirname(dentro(n)), { recursive: true });
    fs.writeFileSync(dentro(n), t.startsWith('data:') ? Buffer.from(t.split(',')[1], 'base64') : t);
  }
  cache = archivos;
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
  v.loadFile('index.html');
});
app.on('window-all-closed', () => app.quit());
