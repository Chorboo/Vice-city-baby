const { contextBridge, ipcRenderer: ipc } = require('electron');
contextBridge.exposeInMainWorld('disco', {
  abrir: () => ipc.invoke('abrir'),
  guardar: (escena, archivos) => ipc.invoke('guardar', escena, archivos),
  nuevo: nombre => ipc.invoke('nuevo', nombre),
  elegir: () => ipc.invoke('elegir'),
  ver: () => ipc.invoke('ver'),
  motor: () => ipc.invoke('motor')
});
