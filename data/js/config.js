/* Configuration page: Load, Save, Show/Hide, WiFi Scan */

var FIELDS=['apMode','ssid','password','dhcp','mqttEnabled','mqttTLS','mqttServer',
  'mqttPort','mqttUser','mqttPassword','mqttTopic','apiEnabled','apiTLS','apiEndpoint',
  'apiUser','apiToken','servoMin','servoMax','fillAngleMax','fillAngleMin','fineAngle'];
var CHECKBOXES=['apMode','dhcp','mqttEnabled','mqttTLS','apiEnabled','apiTLS'];

function loadConfig(){
  fetch('/api/config').then(function(r){return r.json()}).then(function(d){
    FIELDS.forEach(function(f){
      var el=document.getElementById(f);if(!el)return;
      if(CHECKBOXES.indexOf(f)>=0)el.checked=!!d[f];
      else if(d[f]!==undefined)el.value=d[f];
    });
    updateVisibility();
  });
}

// Password fields: only send if user typed something (non-empty)
var PASSWORD_FIELDS=['password','mqttPassword','apiToken'];

function saveConfig(){
  var btn=document.querySelector('button[onclick="saveConfig()"]');
  if(btn){btn.disabled=true;btn.textContent='...';}

  var data={};
  FIELDS.forEach(function(f){
    var el=document.getElementById(f);if(!el)return;
    if(CHECKBOXES.indexOf(f)>=0)data[f]=el.checked;
    else if(PASSWORD_FIELDS.indexOf(f)>=0){if(el.value!=='')data[f]=el.value}
    else if(el.type==='number')data[f]=el.value===''?0:Number(el.value);
    else data[f]=(f==='ssid')?el.value.trim():el.value;
  });

  toast('Speichere... AP='+(data.apMode?'an':'aus')+' SSID='+(data.ssid||'(leer)'));

  function done(msg,color){
    toast(msg,color);
    if(btn){btn.disabled=false;btn.textContent='Speichern';}
  }

  var ctrl=new AbortController();
  var timer=setTimeout(function(){ctrl.abort();},5000);

  fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify(data),signal:ctrl.signal
  }).then(function(r){clearTimeout(timer);return r.json()}).then(function(d){
    if(d.error){done('Fehler: '+d.error,'red');return;}
    var apStr=d.hasOwnProperty('apMode')?(d.apMode?'AP-Modus':'WLAN-Client'):'';
    var ssidStr=d.hasOwnProperty('ssid')?' SSID='+d.ssid:'';
    done((d.status||'Gespeichert')+' — '+apStr+ssidStr);
  }).catch(function(e){
    clearTimeout(timer);
    done(e.name==='AbortError'?'Timeout — bitte nochmal versuchen':('Fehler: '+e),'red');
  });
}

function updateVisibility(){
  var ap=document.getElementById('apMode').checked;
  toggle('client-section',!ap);
  var dhcp=document.getElementById('dhcp').checked;
  toggle('static-ip-section',!dhcp&&!ap);
  toggle('mqtt-section',document.getElementById('mqttEnabled').checked);
  toggle('api-section',document.getElementById('apiEnabled').checked);
}

function toggle(id,show){
  var el=document.getElementById(id);
  if(!el)return;
  if(show){el.classList.add('section','visible')}
  else{el.classList.remove('visible');el.classList.add('section')}
}

// Toggle password visibility
function togglePw(id){
  var el=document.getElementById(id);
  var show=el.type==='password';
  el.type=show?'text':'password';
  var btn=document.querySelector('button[onclick="togglePw(\''+id+'\')"]');
  if(btn)btn.textContent=show?'🙈':'👁';
}

// --- WiFi Scan (async: start scan, then poll for results) ---

var scanPollTimer=null;

function scanWifi(){
  var btn=document.getElementById('btn-scan');
  btn.disabled=true;btn.textContent='...';
  var listEl=document.getElementById('network-list');
  var resultsEl=document.getElementById('scan-results');
  listEl.innerHTML='<div class="scan-spinner">Suche Netzwerke...</div>';
  resultsEl.classList.remove('hidden');

  // Step 1: Start async scan
  fetch('/api/wifi/scan',{method:'POST'}).then(function(r){return r.json()}).then(function(){
    // Step 2: Poll for results every 500ms
    if(scanPollTimer)clearInterval(scanPollTimer);
    scanPollTimer=setInterval(pollScanResults,500);
  }).catch(function(e){
    btn.disabled=false;btn.textContent='Suchen';
    toast('Scan error: '+e,'red');
  });
}

function pollScanResults(){
  fetch('/api/wifi/results').then(function(r){return r.json()}).then(function(d){
    if(d.scanning)return; // Still scanning, keep polling

    // Scan complete — stop polling
    clearInterval(scanPollTimer);scanPollTimer=null;
    var btn=document.getElementById('btn-scan');
    btn.disabled=false;btn.textContent='Suchen';

    var listEl=document.getElementById('network-list');
    listEl.innerHTML='';
    var nets=d.networks||[];

    if(nets.length===0){
      listEl.innerHTML='<div class="scan-spinner">Keine Netzwerke gefunden</div>';
      return;
    }

    // Sort by signal strength, deduplicate
    nets.sort(function(a,b){return b.rssi-a.rssi});
    var seen={};
    nets.forEach(function(n){
      if(seen[n.ssid])return;
      seen[n.ssid]=true;
      var div=document.createElement('div');
      div.className='net-item';
      div.innerHTML='<span class="lock">'+(n.enc?'🔒':'')+'</span>'
        +'<span class="ssid">'+escHtml(n.ssid)+'</span>'
        +'<span class="signal">'+signalBars(n.rssi)+' '+n.rssi+'dBm</span>';
      div.onclick=function(){selectNetwork(n.ssid)};
      listEl.appendChild(div);
    });
  }).catch(function(){
    // Poll error — stop and reset
    clearInterval(scanPollTimer);scanPollTimer=null;
    var btn=document.getElementById('btn-scan');
    btn.disabled=false;btn.textContent='Suchen';
  });
}

function selectNetwork(ssid){
  document.getElementById('ssid').value=ssid;
  document.getElementById('scan-results').classList.add('hidden');
  document.getElementById('password').focus();
  // Switch to client mode
  document.getElementById('apMode').checked=false;
  updateVisibility();
  toast('SSID: '+ssid);
}

function signalBars(rssi){
  if(rssi>=-50)return '▂▄▆█';
  if(rssi>=-60)return '▂▄▆░';
  if(rssi>=-70)return '▂▄░░';
  return '▂░░░';
}

function escHtml(s){
  var d=document.createElement('div');d.textContent=s;return d.innerHTML;
}

// --- Servo Test ---

function testServo(field){
  var val=parseInt(document.getElementById(field).value);
  if(isNaN(val))return;
  fetch('/api/servo/test',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({angle:val})
  }).then(function(r){return r.json()}).then(function(d){
    toast('Servo: '+d.angle+'°');
  });
}

function toast(msg,color){
  var el=document.getElementById('toast');
  el.textContent=msg;el.style.background=color||'#333';
  el.classList.add('show');setTimeout(function(){el.classList.remove('show')},3000);
}

// Event listeners for show/hide
['apMode','dhcp','mqttEnabled','apiEnabled'].forEach(function(id){
  document.getElementById(id).addEventListener('change',updateVisibility);
});

// Auto-switch to client mode when SSID is changed manually
document.getElementById('ssid').addEventListener('input',function(){
  if(this.value.trim().length>0){
    document.getElementById('apMode').checked=false;
    updateVisibility();
  }
});

loadConfig();
