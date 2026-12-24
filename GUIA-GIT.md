# Flujo de trabajo con Git y GitHub

## Antes de empezar

Cada persona trabaja en su propia rama. No trabajen directamente sobre `main`
ni suban carpetas de compilación o archivos generados.

```bash
git switch main
git pull
git switch -c feature/nombre-del-cambio
```

Si la rama ya existe en GitHub:

```bash
git fetch origin
git switch nombre-de-la-rama
git pull
```

## Guardar y subir cambios

Desde la carpeta del proyecto:

```bash
git status
git add ruta/al/archivo.sh
git add ruta/de/otros-archivos
git diff --cached
git commit -m "Describe brevemente el cambio"
git push -u origin nombre-de-la-rama
```

Después, abran un Pull Request en GitHub para integrar los cambios. Revisen
`git status` y `git diff --cached` antes del commit: eviten `git add .` si hay
salidas de compilación, ejecutables o archivos temporales sin revisar.

## Si un `.sh` no aparece en GitHub

1. Comprueben si está ignorado:

   ```bash
   git check-ignore -v ruta/al/archivo.sh
   ```

2. Si el resultado no muestra ninguna regla, agréguenlo explícitamente con
   `git add ruta/al/archivo.sh`. Git no sube archivos solo porque existan en la
   carpeta.
3. Si está ignorado por error, corrijan la regla correspondiente en `.gitignore`.
   Si ya estaba ignorado pero quieren agregarlo sin cambiar esa regla:

   ```bash
   git add -f ruta/al/archivo.sh
   ```

4. Verifiquen que el archivo quedó preparado antes del commit:

   ```bash
   git status
   git diff --cached --name-status
   ```

Los scripts `.sh` que ya están versionados en este repositorio incluyen
`Glados/v1/ejecutar.sh`, `Glados/v1/instalar.sh` y scripts de versiones más
nuevas. Git también conserva su permiso de ejecución cuando está registrado;
para marcar uno como ejecutable:

```bash
chmod +x ruta/al/archivo.sh
git add ruta/al/archivo.sh
```

## Cada vez que retomen el trabajo

```bash
git switch nombre-de-la-rama
git pull
```

Al terminar, repitan el flujo de guardar y subir. Así cada cambio queda como
un commit recuperable y el equipo puede revisar la rama antes de integrarla.
