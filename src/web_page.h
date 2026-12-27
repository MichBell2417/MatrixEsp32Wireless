#pragma once
#include <Arduino.h>

const char WEB_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Matrice Magica</title>
<style>
body{margin:0;padding:16px;background:#15101f;color:#eee;font-family:system-ui,sans-serif}
main{max-width:420px;margin:auto}
h1{text-align:center;color:#ffb347;margin:4px 0 16px}
h2{font-size:1rem;color:#c9a7ff;margin:24px 0 8px}
input[type=text],select,button{font-size:1rem;border-radius:8px;border:1px solid #4a3a68;background:#241b36;color:#eee;padding:10px}
button{cursor:pointer}
button:active{background:#4a3a68}
.row{display:flex;gap:8px}
.row input{flex:1;min-width:0}
.grid{display:grid;gap:8px}
#images{grid-template-columns:repeat(4,1fr)}
#anims{grid-template-columns:repeat(2,1fr)}
#images button{display:flex;flex-direction:column;align-items:center;gap:6px;font-size:.75rem;padding:8px 2px}
canvas{width:48px;height:48px}
#pad{display:grid;grid-template-columns:repeat(8,1fr);gap:4px;touch-action:none;margin-bottom:8px}
#pad div{aspect-ratio:1;border-radius:50%;background:#3a2c50;cursor:pointer}
#pad div.on{background:#ff5040}
label{display:block;margin:10px 0}
input[type=range]{width:100%}
#msg{text-align:center;min-height:1.4em;color:#ff8080}
#battery{text-align:center;font-size:.9rem;color:#8fe39a}
#battery.media{color:#ffd166}
#battery.in-carica{color:#6fd3ff}
#battery.scarica{color:#ff6060;font-weight:600}
</style>
</head>
<body>
<main>
<h1>Matrice Magica</h1>
<div id="battery"></div>
<div id="msg"></div>

<h2>Scrivi una parola</h2>
<form id="textForm" class="row">
<input type="text" id="text" maxlength="64" placeholder="Ciao!" autocomplete="off">
<button>Mostra</button>
</form>

<h2>Disegna</h2>
<div id="pad"></div>
<div class="row">
<button id="clear">Cancella</button>
<button id="invert">Inverti</button>
<button id="showDraw">Mostra disegno</button>
</div>

<h2>Immagini</h2>
<div id="images" class="grid"></div>

<h2>Animazioni</h2>
<div id="anims" class="grid"></div>

<h2>Regolazioni</h2>
<label>Velocit&agrave;<input type="range" id="speed" min="1" max="10"></label>
<label>Luminosit&agrave;<input type="range" id="bright" min="0" max="15"></label>
<label>Rotazione
<select id="rot">
<option value="0">0&deg;</option>
<option value="1">90&deg;</option>
<option value="2">180&deg;</option>
<option value="3">270&deg;</option>
</select></label>
<label><input type="checkbox" id="mirror"> Specchia l'immagine</label>
<button id="off">Spegni</button>
<p style="text-align:center;margin-top:24px"><a href="/update" style="color:#c9a7ff">Aggiorna il firmware</a></p>
</main>

<script>
const $=id=>document.getElementById(id);

async function send(url,data){
  try{
    const r=await fetch(url,{method:'POST',body:new URLSearchParams(data)});
    $('msg').textContent=r.ok?'':'Errore: '+await r.text();
  }catch(e){
    $('msg').textContent='Scheda non raggiungibile';
  }
}

function preview(rows){
  const c=document.createElement('canvas');
  c.width=c.height=64;
  const g=c.getContext('2d');
  rows.forEach((row,y)=>{
    for(let x=0;x<8;x++){
      g.fillStyle=row&(128>>x)?'#ff5040':'#3a2c50';
      g.beginPath();
      g.arc(x*8+4,y*8+4,3,0,7);
      g.fill();
    }
  });
  return c;
}

function button(box,label,url,id){
  const b=document.createElement('button');
  b.append(label);
  b.onclick=()=>send(url,{id});
  $(box).append(b);
  return b;
}

const rows=[0,0,0,0,0,0,0,0];
const dots=[];
let sending=false,pending=false,paint=null;

function refresh(){
  dots.forEach((d,i)=>d.classList.toggle('on',!!(rows[i>>3]&(128>>(i&7)))));
}

// una richiesta alla volta: mentre si trascina parte solo l'ultimo disegno
async function sendDrawing(){
  pending=true;
  if(sending)return;
  sending=true;
  while(pending){
    pending=false;
    await send('/draw',{rows:rows.map(r=>r.toString(16).padStart(2,'0')).join('')});
  }
  sending=false;
}

function setDot(i,on){
  const bit=128>>(i&7),y=i>>3;
  if(!!(rows[y]&bit)===on)return;
  rows[y]^=bit;
  refresh();
  sendDrawing();
}

for(let i=0;i<64;i++){
  const d=document.createElement('div');
  d.dataset.i=i;
  dots.push(d);
  $('pad').append(d);
}
// il primo punto toccato decide se si accende o si spegne
$('pad').onpointerdown=e=>{
  const i=e.target.dataset.i;
  if(i===undefined)return;
  e.preventDefault();
  $('pad').setPointerCapture(e.pointerId);
  paint=!e.target.classList.contains('on');
  setDot(+i,paint);
};
$('pad').onpointermove=e=>{
  if(paint===null)return;
  const t=document.elementFromPoint(e.clientX,e.clientY);
  if(t&&t.parentNode===$('pad'))setDot(+t.dataset.i,paint);
};
$('pad').onpointerup=$('pad').onpointercancel=()=>paint=null;

$('clear').onclick=()=>{rows.fill(0);refresh();sendDrawing();};
$('invert').onclick=()=>{rows.forEach((r,y)=>rows[y]=r^255);refresh();sendDrawing();};
$('showDraw').onclick=sendDrawing;

async function load(){
  try{
    const d=await (await fetch('/info')).json();
    d.images.forEach(i=>button('images',i.name,'/image',i.id).prepend(preview(i.rows)));
    d.animations.forEach(a=>button('anims',a.name,'/anim',a.id));
    d.drawing.forEach((r,y)=>rows[y]=r);
    refresh();
    $('speed').value=d.speed;
    $('bright').value=d.brightness;
    $('rot').value=d.rotation;
    $('mirror').checked=d.mirror;
  }catch(e){
    $('msg').textContent='Caricamento fallito, ricarica la pagina';
  }
}

$('textForm').onsubmit=e=>{
  e.preventDefault();
  send('/text',{text:$('text').value});
};
['speed','bright','rot','mirror'].forEach(id=>{
  $(id).onchange=()=>send('/settings',{
    speed:$('speed').value,
    brightness:$('bright').value,
    rotation:$('rot').value,
    mirror:$('mirror').checked?1:0
  });
});
$('off').onclick=()=>send('/off',{});

async function battery(){
  try{
    const b=await (await fetch('/battery')).json();
    $('battery').textContent='Batteria '+b.level+' ('+b.volts.toFixed(2)+' V)';
    $('battery').className=b.level.replace(' ','-');
  }catch(e){
    $('battery').textContent='';
  }
}
battery();
setInterval(battery,10000);
load();
</script>
</body>
</html>
)rawliteral";

// [OTA] ATTENZIONE: nella pagina di aggiornamento testi e stile sono liberi.
// Vanno mantenuti lo script, gli id degli elementi (file, go, drop, bar, fill,
// msg) e l'invio a /update con il campo "firmware". Un errore nello script
// blocca il caricamento dalla pagina.
const char UPDATE_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Aggiorna firmware</title>
<style>
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;background:radial-gradient(circle at top,#2e2150,#15101f 70%);color:#eee;font-family:system-ui,sans-serif}
main{box-sizing:border-box;width:calc(100% - 32px);max-width:380px;padding:28px 22px;background:#1e1730;border:1px solid #4a3a68;border-radius:20px;box-shadow:0 12px 40px #0008;text-align:center}
h1{margin:0 0 6px;font-size:1.4rem;color:#ffb347}
p{margin:0 0 20px;color:#b9aed0;font-size:.9rem}
#drop{display:block;padding:28px 12px;border:2px dashed #6b539a;border-radius:14px;cursor:pointer;color:#c9a7ff;overflow-wrap:anywhere}
#drop.ready{border-style:solid;border-color:#ffb347;color:#ffb347}
input{display:none}
button{width:100%;margin-top:16px;padding:14px;font-size:1rem;font-weight:600;border:0;border-radius:12px;background:linear-gradient(90deg,#ffb347,#ff5f6d);color:#1e1730;cursor:pointer}
button:disabled{opacity:.4;cursor:default}
#bar{height:10px;margin-top:18px;border-radius:5px;background:#3a2c50;overflow:hidden;visibility:hidden}
#fill{height:100%;width:0;background:linear-gradient(90deg,#c9a7ff,#ffb347);transition:width .2s}
#msg{min-height:1.4em;margin:12px 0}
a{color:#c9a7ff;font-size:.9rem}
</style>
</head>
<body>
<main>
<h1>Aggiorna il firmware</h1>
<p>Scegli il file firmware.bin e non togliere corrente fino alla fine.</p>
<label id="drop" for="file">Tocca per scegliere il file</label>
<input type="file" id="file" accept=".bin,.bin.gz">
<button id="go" disabled>Aggiorna</button>
<div id="bar"><div id="fill"></div></div>
<div id="msg"></div>
<a href="/">Torna al sito</a>
</main>

<script>
const $=id=>document.getElementById(id);

$('file').onchange=()=>{
  const f=$('file').files[0];
  $('drop').textContent=f?f.name+' ('+Math.round(f.size/1024)+' KB)':'Tocca per scegliere il file';
  $('drop').classList.toggle('ready',!!f);
  $('go').disabled=!f;
  $('msg').textContent='';
};

function fail(text){
  $('msg').textContent=text;
  $('go').disabled=$('file').disabled=false;
}

// [OTA] NON TOCCARE: invio del firmware
$('go').onclick=()=>{
  const data=new FormData();
  data.append('firmware',$('file').files[0]);
  const x=new XMLHttpRequest();
  x.open('POST','/update');
  x.upload.onprogress=e=>{
    const n=Math.round(e.loaded*100/e.total);
    $('fill').style.width=n+'%';
    $('msg').textContent='Caricamento '+n+'%';
  };
  x.onload=()=>{
    if(x.status!==200||!x.responseText.includes('Success')){
      fail(x.responseText||'Aggiornamento fallito');
      return;
    }
    let s=15;
    const tick=()=>{
      $('msg').textContent='Fatto! La scheda si riavvia... '+s;
      if(s--)setTimeout(tick,1000);
      else location.href='/';
    };
    tick();
  };
  x.onerror=()=>fail('Connessione persa, riprova');
  $('go').disabled=$('file').disabled=true;
  $('bar').style.visibility='visible';
  $('fill').style.width='0';
  x.send(data);
};
// [OTA] FINE
</script>
</body>
</html>
)rawliteral";
