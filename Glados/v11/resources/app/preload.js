const { contextBridge, ipcRenderer: ipc } = require('electron');
contextBridge.exposeInMainWorld('disco', {
  abrir: () => ipc.invoke('abrir'),
  guardar: (escena, archivos) => ipc.invoke('guardar', escena, archivos),
  nuevo: nombre => ipc.invoke('nuevo', nombre),
  elegir: () => ipc.invoke('elegir'),
  ver: () => ipc.invoke('ver'),
  ia: { clave: k => ipc.invoke('ia-clave', k), preguntar: (s, m) => ipc.invoke('ia-preguntar', s, m) },
  motor: () => ipc.invoke('motor')
});
