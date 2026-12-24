import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';

async function medir(path) {
  const codigo=readFileSync(path,'utf8').match(/FISICAS_WASM\s*=\s*['"]([^'"]+)/)[1];
  const f=(await WebAssembly.instantiate(Buffer.from(codigo,'base64'))).instance.exports;
  const inicio=performance.now();
  for(let i=0;i<12000;i++) {
    assert.equal(f.crear(),i);
    f.config(i,(i%100)*3,0,20+Math.floor(i/100)*3,1,1,1,0,1,1,0,1,1);
  }
  const crear=performance.now()-inicio;
  f.config(0,0,-1,0,100,2,100,0,1,1,0,1,1);
  f.config(8000,5,1,0,1,2,4,0,1,1,0,1,1);
  f.config(11999,2,3,3,1,1,1,1,1,1,.1,1,1);
  const prueba=()=>{
    const estado=[];
    f.reiniciar();
    for(let i=0;i<180;i++){
      if(i===90) { f.quitar(8000); assert.equal(f.crear(),8000); f.config(8000,10,1,0,1,2,4,0,1,1,0,1,1); }
      f.paso(6,0,i===5,1/60);
      estado.push(f.posX(),f.posY(),f.posZ(),f.cy(11999));
      if(i===89)assert.ok(f.posX()>4 && f.posX()<4.2);
    }
    assert.ok(f.posX()>9 && f.posX()<9.2);
    assert.equal(f.posY(),0);
    assert.equal(f.cy(11999),.5);
    f.config(8000,5,1,0,1,2,4,0,1,1,0,1,1);
    return estado;
  };
  const estado=prueba();
  const tiempos=[];
  for(let i=0;i<5;i++){ const t=performance.now(); prueba(); tiempos.push(performance.now()-t); }
  console.log(path, '12000 cuerpos: crear',crear.toFixed(2),'ms, 180 pasos (mediana)',tiempos.sort((a,b)=>a-b)[2].toFixed(2),'ms');
  return estado;
}
const resultado=await medir('resources/app/wasm.js');
if(process.argv[2]) assert.deepEqual(resultado,await medir(process.argv[2]));
