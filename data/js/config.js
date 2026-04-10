/* Konfigurationsseite: Laden, Speichern, Show/Hide */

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
    toast(d.error||d.status||'Gespeichert');
  }).catch(function(e){toast('Fehler: '+e,'red')});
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
  if(el)el.classList.toggle('visible',show);
  if(el)el.classList.toggle('section',!show);
  if(show&&el)el.classList.add('section','visible');
}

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

// Event-Listener fuer Show/Hide
['apMode','dhcp','mqttEnabled','apiEnabled'].forEach(function(id){
  document.getElementById(id).addEventListener('change',updateVisibility);
});
document.getElementById('config-form').addEventListener('submit',saveConfig);

loadConfig();
