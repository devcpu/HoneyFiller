/* OTA Firmware Upload */
var dropArea=document.getElementById('upload-area');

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

  var xhr=new XMLHttpRequest();
  xhr.open('POST','/api/update');

  xhr.upload.onprogress=function(e){
    if(e.lengthComputable){
      var pct=Math.round(e.loaded/e.total*100);
      document.getElementById('upload-progress').style.width=pct+'%';
      setStatus('Hochladen: '+pct+'%');
    }
  };

  xhr.onload=function(){
    if(xhr.status===200){
      setStatus('Update erfolgreich! Neustart...');
      document.getElementById('upload-progress').style.width='100%';
      setTimeout(function(){location.href='/'},8000);
    }else{
      try{var d=JSON.parse(xhr.responseText);setStatus('Fehler: '+(d.error||xhr.statusText),'red')}
      catch(e){setStatus('Fehler: '+xhr.statusText,'red')}
    }
  };
  xhr.onerror=function(){setStatus('Upload fehlgeschlagen','red')};

  var formData=new FormData();
  formData.append('firmware',file);
  xhr.send(formData);
}

function setStatus(msg,color){
  var el=document.getElementById('upload-status');
  el.textContent=msg;
  el.style.color=color||'#333';
}
