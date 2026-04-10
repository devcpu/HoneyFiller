/* OTA Firmware Upload with server-side progress polling */
var dropArea=document.getElementById('upload-area');
var progressPollTimer=null;

['dragenter','dragover'].forEach(function(e){
  dropArea.addEventListener(e,function(ev){ev.preventDefault();dropArea.classList.add('dragging')});
});
['dragleave','drop'].forEach(function(e){
  dropArea.addEventListener(e,function(ev){ev.preventDefault();dropArea.classList.remove('dragging')});
});
dropArea.addEventListener('drop',function(e){
  if(e.dataTransfer.files.length)document.getElementById('fw-file').files=e.dataTransfer.files;
});

function doUpload(){
  var fileInput=document.getElementById('fw-file');
  if(!fileInput.files.length){setStatus('Bitte Datei auswählen','red');return}
  var file=fileInput.files[0];
  if(!file.name.endsWith('.bin')){setStatus('Nur .bin Dateien','red');return}
  if(!confirm('Firmware-Update mit "'+file.name+'" starten?'))return;

  // Start polling server-side progress
  startProgressPoll();

  var xhr=new XMLHttpRequest();
  xhr.open('POST','/api/update');

  xhr.upload.onprogress=function(e){
    if(e.lengthComputable){
      var pct=Math.round(e.loaded/e.total*100);
      setProgress(pct);
      setStatus('Hochladen: '+pct+'%');
    }
  };

  xhr.onload=function(){
    stopProgressPoll();
    if(xhr.status===200){
      setStatus('Update erfolgreich! Neustart...');
      setProgress(100);
      setTimeout(function(){location.href='/'},8000);
    }else{
      try{var d=JSON.parse(xhr.responseText);setStatus('Fehler: '+(d.error||xhr.statusText),'red')}
      catch(e){setStatus('Fehler: '+xhr.statusText,'red')}
    }
  };
  xhr.onerror=function(){
    stopProgressPoll();
    setStatus('Upload fehlgeschlagen','red');
  };

  var formData=new FormData();
  formData.append('firmware',file);
  xhr.send(formData);
}

function startProgressPoll(){
  stopProgressPoll();
  progressPollTimer=setInterval(function(){
    fetch('/api/update/progress').then(function(r){return r.json()}).then(function(d){
      if(d.active){
        setProgress(d.progress);
        setStatus('Schreibe Flash: '+d.progress+'%');
      }
      if(d.error)setStatus('Fehler: '+d.error,'red');
    }).catch(function(){});
  },500);
}

function stopProgressPoll(){
  if(progressPollTimer){clearInterval(progressPollTimer);progressPollTimer=null}
}

function setProgress(pct){
  document.getElementById('upload-progress').style.width=pct+'%';
}

function setStatus(msg,color){
  var el=document.getElementById('upload-status');
  el.textContent=msg;
  el.style.color=color||'#333';
}
