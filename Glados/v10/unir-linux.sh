#!/bin/sh
set -e
cd "$(dirname "$0")"
cat Glados-linux.tar.gz.001 Glados-linux.tar.gz.002 Glados-linux.tar.gz.003 Glados-linux.tar.gz.004 > Glados-linux.tar.gz
tar -xzf Glados-linux.tar.gz
echo "Listo. Ejecuta Glados-linux-x64/Glados"
