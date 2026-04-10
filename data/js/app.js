/* Hauptseite: WebSocket Live-Updates + Steuerung */
var ws, reconnTimer;
var STATES=['Bereit','Glas erkannt','Tariere...','Hauptfüllung','Feinfüllung','Schließe...','Nachlauf','Fertig','Glas entnommen','NOTAUS','Fehler'];
var MODES=['Gestoppt','Handbetrieb','Automatik'];
var MODE_CSS=['mode-stopped','mode-manual','mode-auto'];

function connectWS(){
  if(ws&&ws.readyState<2)return;
  ws=new WebSocket('ws://'+location.host+'/ws');
  ws.onopen=function(){console.log('WS connected')};
  ws.onclose=function(){reconnTimer=setTimeout(connectWS,3000)};
  ws.onmessage=function(e){
    try{var d=JSON.parse(e.data);updateUI(d)}catch(ex){}
  };
}

function updateUI(d){
  var el;
  el=document.getElementById('weight-value');if(el)el.textContent=d.w.toFixed(1);
  el=document.getElementById('net-weight');if(el)el.textContent=d.nw.toFixed(1);
  el=document.getElementById('jar-count');if(el)el.textContent=d.cnt;

  var pct=Math.round(d.pr*100);
  el=document.getElementById('progress-fill');if(el)el.style.width=pct+'%';

  // State
  el=document.getElementById('state-text');
  if(el)el.textContent=d.pa>0?'NOTAUS':(STATES[d.st]||'?');

  // Mode badge
  el=document.getElementById('mode-badge');
  if(el){
    var mi=d.pa>0?3:d.mo;
    el.textContent=mi==3?'NOTAUS':(MODES[d.mo]||'?');
    el.className='mode-badge '+(mi==3?'mode-panic':MODE_CSS[d.mo]||'');
  }
}

function api(method,url,body,cb){
  var opts={method:method,headers:{'Content-Type':'application/json'}};
  if(body)opts.body=JSON.stringify(body);
  fetch(url,opts).then(function(r){return r.json()}).then(function(d){
    if(d.error)toast(d.error,'red');
    else if(cb)cb(d);
    else if(d.status)toast(d.status);
  }).catch(function(e){toast('Fehler: '+e,'red')});
}

function setMode(m){api('POST','/api/control/mode',{mode:m})}
function control(a){api('POST','/api/control/'+a)}
function adjust(key,val){
  var body={};body[key]=val;
  api('POST','/api/expert/adjust',body,function(){loadConfig()});
}

function loadConfig(){
  api('GET','/api/config',null,function(d){
    var el;
    el=document.getElementById('batch-nr');if(el)el.textContent=d.batchNumber||'-';
    el=document.getElementById('fill-date');if(el)el.textContent=d.fillDate||'-';
    el=document.getElementById('target-wt');if(el)el.textContent=d.targetWeight||'-';
    el=document.getElementById('fill-angle');if(el)el.textContent=d.fillAngleMax+'°';
    el=document.getElementById('fine-angle');if(el)el.textContent=d.fineAngle+'°';
    // Book-Button nur wenn MQTT oder API aktiv
    var btnBook=document.getElementById('btn-book');
    if(btnBook){btnBook.classList.toggle('hidden',!d.mqttEnabled&&!d.apiEnabled)}
  });
}

function toast(msg,color){
  var el=document.getElementById('toast');
  el.textContent=msg;el.style.background=color||'#333';
  el.classList.add('show');
  setTimeout(function(){el.classList.remove('show')},3000);
}

// Expert toggle
document.getElementById('expert-toggle').addEventListener('change',function(){
  document.getElementById('expert-controls').classList.toggle('hidden',!this.checked);
});

// Init
connectWS();
loadConfig();
