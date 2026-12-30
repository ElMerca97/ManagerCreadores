// node carteles.mjs <salida.png>: dibuja los carteles de la ciudad (nombres de calles, comercios, señales) según carteles.json, con Chrome sin ventana
import fs from 'node:fs'; import path from 'node:path'; import os from 'node:os'; import { execFileSync } from 'node:child_process'; import { fileURLToPath, pathToFileURL } from 'node:url';
const aqui = path.dirname(fileURLToPath(import.meta.url)), salida = path.resolve(process.argv[2]);
const celdas = JSON.parse(fs.readFileSync(path.join(aqui, 'carteles.json'), 'utf8'));
const html = `<!doctype html><meta charset=utf8><style>*{margin:0}body{background:#888;overflow:hidden}</style><canvas id=c width=2048 height=2048></canvas><script>
const C=${JSON.stringify(celdas)},g=c.getContext('2d');
const P=[['#b3202a','#fff'],['#12508c','#fff'],['#f2efe6','#1c2f55'],['#1f6b3a','#fff'],['#f0b51d','#23180a'],['#2b2b2e','#f3d27a'],['#f4f4f2','#b3202a'],['#6d2f6e','#fff'],['#0e7c86','#fff'],['#e2571d','#fff']];
const F=['900 34px "Arial Narrow"','700 34px Bahnschrift','400 34px Impact','italic 700 34px Georgia'];
const h=s=>{let a=7;for(const k of s)a=(a*31+k.charCodeAt(0))>>>0;return a};
function texto(t,x,y,w,al,f,col){g.fillStyle=col;g.textAlign='center';g.textBaseline='middle';let m=al;g.font=f.replace(/\\d+px/,m+'px');while(g.measureText(t).width>w&&m>8){m--;g.font=f.replace(/\\d+px/,m+'px')}g.fillText(t,x,y)}
for(const[k,[x,y,w,a]]of Object.entries(C)){g.save();g.beginPath();g.rect(x,y,w,a);g.clip();
 if(k==='pare'){g.fillStyle='#c8102e';g.fillRect(x,y,w,a);g.strokeStyle='#fff';g.lineWidth=6;g.beginPath();for(let i=0;i<8;i++){const t=(i+.5)*Math.PI/4;g.lineTo(x+64+62*Math.cos(t),y+64+62*Math.sin(t))}g.closePath();g.stroke();texto('PARE',x+64,y+66,104,46,'700 40px Bahnschrift','#fff')}
 else if(k==='ceda'){g.fillStyle='#fff';g.fillRect(x,y,w,a);g.strokeStyle='#c8102e';g.lineWidth=14;g.beginPath();g.moveTo(x+8,y+10);g.lineTo(x+120,y+10);g.lineTo(x+64,y+116);g.closePath();g.stroke();texto('CEDA',x+64,y+36,60,20,'700 20px Bahnschrift','#111');texto('EL PASO',x+64,y+55,44,14,'700 14px Bahnschrift','#111')}
 else if(k==='parada_cartel'){g.fillStyle='#12508c';g.fillRect(x,y,w,a);g.fillStyle='#fff';g.fillRect(x+28,y+16,72,58);g.fillStyle='#12508c';g.fillRect(x+36,y+24,56,24);g.fillStyle='#fff';for(const q of[44,84]){g.beginPath();g.arc(x+q,y+76,9,0,7);g.fill()}texto('PARADA',x+64,y+106,110,26,'700 26px Bahnschrift','#fff')}
 else if(k.startsWith('c:')){g.fillStyle='#143f7a';g.fillRect(x,y,w,a);g.strokeStyle='#e8eef6';g.lineWidth=2;g.strokeRect(x+3,y+3,w-6,a-6);texto(k.slice(2),x+w/2,y+a/2+1,w-22,20,'700 20px Bahnschrift','#fff')}
 else{const n=h(k),[f,t]=P[n%P.length];g.fillStyle=f;g.fillRect(x,y,w,a);g.fillStyle=t;g.globalAlpha=.85;g.fillRect(x,y+a-5,w,3);g.globalAlpha=1;texto(k,x+w/2,y+a/2-1,w-36,36,F[(n>>>4)%F.length],t)}
 g.restore()}
</script>`;
const tmp = path.join(os.tmpdir(), 'carteles_ciudad.html'); fs.writeFileSync(tmp, html);
execFileSync('C:/Program Files/Google/Chrome/Application/chrome.exe', ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--user-data-dir=' + path.join(os.tmpdir(), 'carteles_chrome'), '--window-size=2048,2048', '--force-device-scale-factor=1', '--screenshot=' + salida, pathToFileURL(tmp).href], { stdio: 'ignore', timeout: 50000 });
console.log(salida, fs.statSync(salida).size);
