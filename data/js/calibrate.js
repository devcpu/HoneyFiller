/* Kalibrierungs-Wizard */
function doTare(){
  document.getElementById('tare-status').textContent='Tariere...';
  fetch('/api/calibrate/tare',{method:'POST'}).then(function(r){return r.json()})
  .then(function(d){
    document.getElementById('tare-status').textContent=d.status||d.error||'OK';
  }).catch(function(e){document.getElementById('tare-status').textContent='Fehler: '+e});
}

function doCalibrate(){
  var w=parseFloat(document.getElementById('cal-weight').value);
  if(!w||w<=0){toast('Gewicht eingeben','red');return}
  document.getElementById('cal-status').textContent='Kalibriere...';
  fetch('/api/calibrate/weight',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({weight:w})
  }).then(function(r){return r.json()})
  .then(function(d){
    document.getElementById('cal-status').textContent=d.status||d.error||'OK';
  }).catch(function(e){document.getElementById('cal-status').textContent='Fehler: '+e});
}

function doWeighGlass(){
  document.getElementById('glass-status').textContent='Wiege...';
  fetch('/api/calibrate/glass',{method:'POST'}).then(function(r){return r.json()})
  .then(function(d){
    var msg=d.message||d.error||'OK';
    if(d.weight!==undefined)msg+=' ('+d.weight.toFixed(1)+' g)';
    document.getElementById('glass-status').textContent=msg;
  }).catch(function(e){document.getElementById('glass-status').textContent='Fehler: '+e});
}

function toast(msg,color){
  var el=document.getElementById('toast');
  el.textContent=msg;el.style.background=color||'#333';
  el.classList.add('show');setTimeout(function(){el.classList.remove('show')},3000);
}
