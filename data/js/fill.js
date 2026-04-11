/* Abfüllung settings page: load and save filling parameters */

var FILL_FIELDS=['targetWeight','emptyGlassWeight','glassTolerance','fineThresholdPct',
  'batchNumber','fillDate','honeyType','harvestDate','bucketNumber'];

function loadFill(){
  fetch('/api/config').then(function(r){return r.json()}).then(function(d){
    FILL_FIELDS.forEach(function(f){
      var el=document.getElementById(f);if(!el)return;
      if(d[f]!==undefined)el.value=d[f];
    });
  });
}

function saveFill(){
  var btn=document.querySelector('button[onclick="saveFill()"]');
  if(btn){btn.disabled=true;btn.textContent='...';}

  var data={};
  FILL_FIELDS.forEach(function(f){
    var el=document.getElementById(f);if(!el)return;
    if(el.type==='number')data[f]=el.value===''?0:Number(el.value);
    else data[f]=el.value;
  });

  toast('Speichere...');

  function done(msg,color){
    toast(msg,color);
    if(btn){btn.disabled=false;btn.textContent='Speichern';}
  }

  var ctrl=new AbortController();
  var timer=setTimeout(function(){ctrl.abort();},5000);

  fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify(data),signal:ctrl.signal
  }).then(function(r){clearTimeout(timer);return r.json()}).then(function(d){
    done(d.error?('Fehler: '+d.error):(d.status||'Gespeichert'));
  }).catch(function(e){
    clearTimeout(timer);
    done(e.name==='AbortError'?'Timeout — bitte nochmal versuchen':('Fehler: '+e),'red');
  });
}

// --- Chargennummer: Freitext oder MHD-Datum ---

function toggleBatchPicker(){
  var row=document.getElementById('batchPickerRow');
  if(row.style.display==='none'||row.style.display===''){
    // Default: heute + 2 Jahre
    var d=new Date();
    d.setFullYear(d.getFullYear()+2);
    document.getElementById('batchDatePicker').value=d.toISOString().slice(0,10);
    row.style.display='flex';
  } else {
    row.style.display='none';
  }
}

function applyBatchDate(){
  var iso=document.getElementById('batchDatePicker').value;
  if(!iso)return;
  var p=iso.split('-');
  // Format: DD.MM.YYYY (deutsches MHD-Format)
  document.getElementById('batchNumber').value=p[2]+'.'+p[1]+'.'+p[0];
  document.getElementById('batchPickerRow').style.display='none';
}

function toast(msg,color){
  var el=document.getElementById('toast');
  el.textContent=msg;el.style.background=color||'#333';
  el.classList.add('show');setTimeout(function(){el.classList.remove('show')},3000);
}

loadFill();
