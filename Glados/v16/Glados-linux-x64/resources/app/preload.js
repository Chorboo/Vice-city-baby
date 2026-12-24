const { contextBridge, ipcRenderer: ipc } = require('electron');
contextBridge.exposeInMainWorld('disco', {
  abrir: () => ipc.invoke('abrir'),
  guardar: (escena, archivos, nombres) => ipc.invoke('guardar', escena, archivos, nombres),
  alProgreso: f => ipc.on('progreso', (e, texto, n) => f(texto, n)),
  nuevo: nombre => ipc.invoke('nuevo', nombre),
  elegir: () => ipc.invoke('elegir'),
  ver: () => ipc.invoke('ver'),
  ia: { clave: k => ipc.invoke('ia-clave', k), preguntar: (s, m) => ipc.invoke('ia-preguntar', s, m) },
  listar: () => ipc.invoke('listar'),
  usar: ruta => ipc.invoke('usar', ruta),
  motor: () => ipc.invoke('motor')
  ,exportarSteam: (html, nombre) => ipc.invoke('exportar-steam-linux', html, nombre)
  ,vulkan: {
    malla: (datos,modo) => ipc.invoke('vulkan-malla', datos, modo),
    iniciar: () => ipc.invoke('vulkan-iniciar'),
    escena: escena => ipc.invoke('vulkan-escena', escena),
    estado: () => ipc.invoke('vulkan-estado')
  }
});
