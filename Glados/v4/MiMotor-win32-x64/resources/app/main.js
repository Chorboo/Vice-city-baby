const { app, BrowserWindow } = require('electron');
app.whenReady().then(() => {
  const v = new BrowserWindow({ width: 1400, height: 850, autoHideMenuBar: true });
  v.loadFile('index.html');
});
app.on('window-all-closed', () => app.quit());
