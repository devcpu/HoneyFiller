/* Configuration page: Load, Save, Show/Hide, WiFi Scan, QR Code */

var FIELDS=['apMode','ssid','password','dhcp','mqttEnabled','mqttTLS','mqttServer',
  'mqttPort','mqttUser','mqttPassword','mqttTopic','apiEnabled','apiTLS','apiEndpoint',
  'apiUser','apiToken','servoMin','servoMax','fillAngleMax','fillAngleMin','fineAngle',
  'targetWeight','emptyGlassWeight','glassTolerance','fineThresholdPct',
  'batchNumber','fillDate','honeyType','harvestDate','bucketNumber'];
var CHECKBOXES=['apMode','dhcp','mqttEnabled','mqttTLS','apiEnabled','apiTLS'];

function loadConfig(){
  fetch('/api/config').then(function(r){return r.json()}).then(function(d){
    FIELDS.forEach(function(f){
      var el=document.getElementById(f);if(!el)return;
      if(CHECKBOXES.indexOf(f)>=0)el.checked=!!d[f];
      else if(d[f]!==undefined)el.value=d[f];
    });
    updateVisibility();
    // Generate AP QR code if in AP mode
    if(d.apMode)generateAPQR(d.ssid,d.password);
  });
}

function saveConfig(e){
  e.preventDefault();
  var data={};
  FIELDS.forEach(function(f){
    var el=document.getElementById(f);if(!el)return;
    if(CHECKBOXES.indexOf(f)>=0)data[f]=el.checked;
    else if(el.type==='number')data[f]=el.value===''?0:Number(el.value);
    else data[f]=el.value;
  });
  fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify(data)
  }).then(function(r){return r.json()}).then(function(d){
    toast(d.error||d.status||'Saved');
  }).catch(function(e){toast('Error: '+e,'red')});
}

function updateVisibility(){
  var ap=document.getElementById('apMode').checked;
  toggle('client-section',!ap);
  toggle('ap-qr-section',ap);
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

// --- WiFi Scan ---

function scanWifi(){
  var btn=document.getElementById('btn-scan');
  btn.disabled=true;btn.textContent='...';
  var listEl=document.getElementById('network-list');
  var resultsEl=document.getElementById('scan-results');
  listEl.innerHTML='<div class="scan-spinner">Suche Netzwerke...</div>';
  resultsEl.classList.remove('hidden');

  fetch('/api/wifi/scan').then(function(r){return r.json()}).then(function(d){
    btn.disabled=false;btn.textContent='🔍 Suchen';
    listEl.innerHTML='';
    var nets=d.networks||[];
    if(nets.length===0){
      listEl.innerHTML='<div class="scan-spinner">Keine Netzwerke gefunden</div>';
      return;
    }
    // Sort by signal strength
    nets.sort(function(a,b){return b.rssi-a.rssi});
    // Deduplicate SSIDs
    var seen={};
    nets.forEach(function(n){
      if(seen[n.ssid])return;
      seen[n.ssid]=true;
      var div=document.createElement('div');
      div.className='net-item';
      div.innerHTML='<span class="lock">'+(n.enc?'🔒':'')+'</span>'
        +'<span class="ssid">'+escHtml(n.ssid)+'</span>'
        +'<span class="signal">'+signalIcon(n.rssi)+' '+n.rssi+'dBm</span>';
      div.onclick=function(){selectNetwork(n.ssid)};
      listEl.appendChild(div);
    });
  }).catch(function(e){
    btn.disabled=false;btn.textContent='🔍 Suchen';
    toast('Scan error: '+e,'red');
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

function signalIcon(rssi){
  if(rssi>=-50)return '▂▄▆█';
  if(rssi>=-60)return '▂▄▆░';
  if(rssi>=-70)return '▂▄░░';
  return '▂░░░';
}

function escHtml(s){
  var d=document.createElement('div');d.textContent=s;return d.innerHTML;
}

// --- WiFi QR Code ---

function parseQR(){
  var input=document.getElementById('wifi-qr-input').value.trim();
  if(!input){toast('QR-String eingeben','red');return}
  fetch('/api/wifi/qr',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({qr:input})
  }).then(function(r){return r.json()}).then(function(d){
    if(d.error){toast(d.error,'red');return}
    toast(d.message||'OK');
    loadConfig(); // Reload to show parsed SSID
  }).catch(function(e){toast('Error: '+e,'red')});
}

/** Generate a QR code SVG for connecting to the ESP32 AP */
function generateAPQR(ssid,password){
  var el=document.getElementById('ap-qr');
  if(!el||!ssid)return;
  // WiFi QR format
  var wifiStr='WIFI:T:WPA;S:'+ssid+';P:'+(password||'')+';H:false;;';
  // Generate QR as simple text fallback (a proper QR lib would be ~4KB extra)
  el.innerHTML='<div style="background:#fff;display:inline-block;padding:12px;border-radius:8px;border:1px solid #ccc">'
    +'<div style="font-size:.75em;color:#888;margin-bottom:6px">WiFi QR-Code</div>'
    +'<div style="font-family:monospace;font-size:.7em;word-break:break-all;max-width:250px;text-align:left">'+escHtml(wifiStr)+'</div>'
    +'<div style="margin-top:8px;font-size:.85em"><b>SSID:</b> '+escHtml(ssid)+'</div>'
    +'<div style="font-size:.85em"><b>Passwort:</b> '+escHtml(password||'(keins)')+'</div>'
    +'</div>'
    +'<div style="font-size:.75em;color:#999;margin-top:4px">Tipp: Diesen Text als QR-Code generieren<br>(z.B. via qr-code-generator.com)</div>';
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
document.getElementById('config-form').addEventListener('submit',saveConfig);

loadConfig();
