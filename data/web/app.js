'use strict';
const $=id=>document.getElementById(id);let token='',config=null,polling=false,scanStarted=0,lastNetworks='',weatherLocation=null,lastLocations='',weatherSearchStarted=0,operationRunning=false;
async function api(path,method='GET',data){
 const headers={};if(token)headers.Authorization='Bearer '+token;if(data!==undefined)headers['Content-Type']='application/json';
 const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),6000);
 try{
  const r=await fetch('/api'+path,{method,headers,body:data===undefined?undefined:JSON.stringify(data),cache:'no-store',signal:controller.signal});
  let result;try{result=await r.json();}catch{throw Error('Réponse du thermostat invalide');}
  if(!r.ok){if(r.status===401||r.status===423){token='';$('dashboard').hidden=true;$('login').hidden=false;if(typeof clearMatterPairing==='function')clearMatterPairing();}const error=Error(result.error||'Erreur de connexion');error.status=r.status;throw error;}return result;
 }catch(e){if(e.name==='AbortError'||e instanceof TypeError)throw Error('Thermostat injoignable. Restez connecté à son Wi-Fi, puis réessayez.');throw e;}finally{clearTimeout(timeout);}
}
const operationDialog=$('operationDialog');
operationDialog.addEventListener('cancel',e=>{if(operationRunning)e.preventDefault();});
$('operationClose').onclick=()=>operationDialog.close();
async function waitOperation(id,timeout){
 const started=Date.now();let lastError='';
 while(Date.now()-started<timeout){
  await new Promise(resolve=>setTimeout(resolve,900));
  try{const result=await api('/operations/'+id);lastError='';if(result.state==='success'||result.state==='error')return result;}
  catch(error){if(!token||(error.status&&error.status<500))throw error;lastError=error.message;}
  if(lastError)text('operationDetail','Le lien Wi-Fi est momentanément interrompu. Attente du résultat…');
 }
 throw Error('Résultat non reçu à temps. Vérifiez la connexion au Wi-Fi du thermostat ; l’opération peut avoir abouti.');
}
async function connectionAction(button,title,submit,timeout=60000){
 if(operationDialog.open)return;
 operationRunning=true;button.disabled=true;operationDialog.dataset.state='pending';text('operationTitle',title);text('operationState','En cours…');text('operationDetail','Veuillez patienter et garder la connexion au thermostat.');$('operationIcon').className='operation-icon pending';$('operationIcon').textContent='';$('operationClose').disabled=true;operationDialog.showModal();
 try{
  const queued=await submit();if(!queued.operation_id)throw Error('Le thermostat n’a pas fourni le suivi de cette opération.');
  const result=await waitOperation(queued.operation_id,timeout),ok=result.state==='success';
  operationDialog.dataset.state=ok?'success':'error';text('operationState',ok?'Opération réussie':'Échec de l’opération');
  text('operationDetail',result.detail+(result.kind==='wifi_scan'&&ok?' · '+result.count+' réseau'+(result.count>1?'x':'')+' disponible'+(result.count>1?'s':'')+'.':''));$('operationIcon').className='operation-icon '+(ok?'success':'error');$('operationIcon').textContent=ok?'✓':'!';
 }catch(error){operationDialog.dataset.state='error';text('operationState','Opération non confirmée');text('operationDetail',error.message);$('operationIcon').className='operation-icon error';$('operationIcon').textContent='!';}
 finally{operationRunning=false;button.disabled=false;$('operationClose').disabled=false;$('operationClose').focus();await poll();}
}
function showTab(name,focus=false){
 for(const tab of document.querySelectorAll('[data-tab]')){const active=tab.dataset.tab===name;tab.setAttribute('aria-selected',String(active));tab.tabIndex=active?0:-1;$(tab.dataset.tab).hidden=!active;if(active&&focus)tab.focus();}
}
for(const tab of document.querySelectorAll('[data-tab]')){
 tab.onclick=()=>showTab(tab.dataset.tab);
 tab.onkeydown=e=>{const tabs=[...document.querySelectorAll('[data-tab]')].filter(tab=>!tab.hidden),i=tabs.indexOf(tab);let next;
  if(e.key==='ArrowRight')next=(i+1)%tabs.length;if(e.key==='ArrowLeft')next=(i+tabs.length-1)%tabs.length;if(e.key==='Home')next=0;if(e.key==='End')next=tabs.length-1;
  if(next!==undefined){e.preventDefault();showTab(tabs[next].dataset.tab,true);}
 };
}
for(const button of document.querySelectorAll('[data-go]'))button.onclick=()=>{showTab(button.dataset.go,true);$('tab-'+button.dataset.go).scrollIntoView({block:'nearest'});};
function scanBusy(active){$('scan').disabled=active;$('scan').textContent=active?'Recherche en cours…':'Rechercher les réseaux';$('networks').setAttribute('aria-busy',String(active));}
function renderNetworks(n){
 const waiting=n.state==='pending';scanBusy(waiting);
 if(waiting){text('scanProgress','Recherche des réseaux 2,4 GHz… Gardez cette connexion Wi-Fi.');}
 else if(n.state==='error'){scanStarted=0;text('scanProgress',n.detail||'La recherche a échoué. Réessayez.');}
 else if(n.state==='ready'){scanStarted=0;text('scanProgress',n.networks.length?n.networks.length+' réseau'+(n.networks.length>1?'x':'')+' disponible'+(n.networks.length>1?'s':'')+' · Touchez votre réseau.':'Aucun réseau 2,4 GHz trouvé. Réessayez ou saisissez son nom ci-dessous.');}
 if(waiting&&scanStarted&&Date.now()-scanStarted>20000){scanBusy(false);text('scanProgress','La recherche prend trop de temps. Vous pouvez réessayer.');}
 const networks=waiting||n.state==='error'?[]:n.networks;const signature=JSON.stringify(networks);if(signature===lastNetworks)return;lastNetworks=signature;
 $('networks').replaceChildren();for(const network of networks){
  const button=document.createElement('button');button.type='button';const name=document.createElement('span'),info=document.createElement('span');name.textContent=network.ssid;info.textContent=network.rssi+' dBm · '+(network.secured?'protégé':'ouvert');button.append(name,info);
  button.onclick=()=>{$('ssid').value=network.ssid;$('wifiOpen').checked=!network.secured;$('wifiPassword').disabled=!network.secured;for(const item of $('networks').children)item.setAttribute('aria-pressed',String(item===button));if(network.secured)$('wifiPassword').focus();};$('networks').append(button);
 }
}
function message(text,error=false){$('globalMessage').textContent=text;$('globalMessage').className='message'+(error?' error':'');}
async function action(button,fn){button.disabled=true;try{await fn();}catch(e){message(e.message,true);$('loginError').textContent=token?'':e.message;}finally{button.disabled=false;}}
function text(id,value){$(id).textContent=value;}
function fill(c){config=c;weatherLocation=c.weather.city?{...c.weather}:null;$('weatherEnabled').checked=c.weather.enabled;$('weatherQuery').value=c.weather.city;showWeatherSelection();$('ssid').value=c.wifi.ssid;$('hostname').value=c.wifi.hostname;$('wifiOpen').checked=c.wifi.open;$('wifiPassword').disabled=c.wifi.open;$('shellyHost').value=c.shelly.host;$('shellyPort').value=c.shelly.port;$('relayId').value=c.shelly.relay_id;$('inverted').checked=c.shelly.inverted;$('simulateShelly').checked=c.shelly.simulate;$('shellyEnabled').checked=c.shelly.enabled;$('mqttHost').value=c.mqtt.host;$('mqttPort').value=c.mqtt.port;$('mqttUser').value=c.mqtt.username;$('mqttTls').checked=c.mqtt.tls;$('mqttEnabled').checked=c.mqtt.enabled;$('mqttCa').value=c.mqtt.ca;$('deviceId').value=c.mqtt.device_id;$('mqttTopicPrefix').value=c.mqtt.topic_prefix||'';for(const id of ['wifiPassword','shellyPassword','mqttPassword'])$(id).value='';previewTopics();}
function locationName(location){return [location.city,location.region,location.country].filter(Boolean).join(' · ');}
function showWeatherSelection(){text('weatherSelected',weatherLocation?locationName(weatherLocation):'Aucune ville sélectionnée.');}
function renderWeatherLocations(result){
 const busy=result.state==='pending';$('weatherSearch').disabled=busy;$('weatherSearch').textContent=busy?'Recherche…':'Rechercher la ville';
 if(result.state!=='idle')text('weatherSearchProgress',busy?'Recherche de votre ville…':result.detail||'Choisissez une ville.');
 if(busy&&weatherSearchStarted&&Date.now()-weatherSearchStarted>20000){$('weatherSearch').disabled=false;text('weatherSearchProgress','La recherche prend trop de temps. Réessayez.');}
 if(!busy)weatherSearchStarted=0;
 const list=result.state==='ready'?result.locations:[],signature=JSON.stringify(list);if(signature===lastLocations)return;lastLocations=signature;$('weatherLocations').replaceChildren();
 for(const location of list){const button=document.createElement('button');button.type='button';button.textContent=locationName(location);button.onclick=()=>{weatherLocation=location;showWeatherSelection();$('weatherEnabled').checked=true;for(const item of $('weatherLocations').children)item.setAttribute('aria-pressed',String(item===button));};$('weatherLocations').append(button);}
}
$('weatherSearchForm').onsubmit=e=>{e.preventDefault();weatherSearchStarted=Date.now();connectionAction($('weatherSearch'),'Recherche de la ville',()=>api('/weather/search','POST',{query:$('weatherQuery').value.trim()}));};
$('weatherForm').onsubmit=e=>{e.preventDefault();action(e.submitter,async()=>{if($('weatherEnabled').checked&&!weatherLocation)throw Error('Recherchez puis sélectionnez votre ville.');await save({weather:{...(weatherLocation||{}),enabled:$('weatherEnabled').checked}});message($('weatherEnabled').checked?'Ville enregistrée. La météo sera affichée sur le cadran.':'Affichage météo désactivé.');await poll();});};
function wifiData(){return {ssid:$('ssid').value,password:$('wifiPassword').value,open:$('wifiOpen').checked};}
function shellyData(){return {host:$('shellyHost').value.trim(),port:Number($('shellyPort').value),relay_id:Number($('relayId').value),password:$('shellyPassword').value,inverted:$('inverted').checked,simulate:$('simulateShelly').checked};}
function previewTopics(){
 const fallback='thermostat/'+$('deviceId').value;
 $('mqttTopicPrefix').placeholder=fallback;
 const base=$('mqttTopicPrefix').value.trim().replace(/\/+$/,'')||fallback;
 const osc=$('mqttHost').value.trim()==='mqtt.opensensorcloud.com';$('oscHelp').hidden=!osc;text('oscTopic','Topic final : '+base+'/telemetry');
 text('topics',osc?base+'/{telemetry,commands} · JSON : mesures, consigne, mode, Shelly, météo':base+'/{telemetry,temperature,humidity,status,events,availability,setpoint/state,setpoint/set,mode/set,commands}');
}
$('mqttHost').oninput=previewTopics;$('mqttTopicPrefix').oninput=previewTopics;$('deviceId').oninput=previewTopics;
function mqttData(){return {host:$('mqttHost').value.trim(),port:Number($('mqttPort').value),username:$('mqttUser').value,password:$('mqttPassword').value,tls:$('mqttTls').checked,enabled:$('mqttEnabled').checked,ca:$('mqttCa').value,device_id:$('deviceId').value,topic_prefix:$('mqttTopicPrefix').value.trim()};}
async function save(patch){const result=await api('/config','PUT',patch);config=result.config;message('Enregistrement en mémoire…');
 const started=Date.now();while(Date.now()-started<15000){const state=await api('/status');if(state.configuration_saved){message('Configuration enregistrée en mémoire.');return result;}await new Promise(resolve=>setTimeout(resolve,300));}
 throw Error('Configuration non enregistrée en mémoire. Gardez le thermostat allumé et réessayez.');}
$('loginForm').onsubmit=e=>{e.preventDefault();action(e.submitter,async()=>{const login=await api('/login','POST',{code:$('code').value.trim().toUpperCase()});token=login.token;$('code').value='';$('loginError').textContent='';fill(await api('/config'));$('login').hidden=true;$('dashboard').hidden=false;showTab('wifi');scanStarted=0;lastNetworks='';await poll();});};
$('scan').onclick=()=>{scanStarted=Date.now();connectionAction($('scan'),'Recherche des réseaux Wi-Fi',()=>api('/wifi/scan','POST',{}));};
$('wifiOpen').onchange=()=>{$('wifiPassword').disabled=$('wifiOpen').checked;};
$('hostnameForm').onsubmit=e=>{e.preventDefault();action(e.submitter,async()=>{await save({wifi:{hostname:$('hostname').value.trim()}});message('Adresse locale enregistrée : http://'+config.wifi.hostname+'.local');await poll();});};
$('wifiForm').onsubmit=e=>{e.preventDefault();connectionAction(e.submitter,'Connexion au réseau Wi-Fi',async()=>{await save({wifi:wifiData()});$('wifiPassword').value='';return api('/wifi/connect','POST',{});});};
$('shellyForm').onsubmit=e=>{e.preventDefault();connectionAction(e.submitter,'Test de connexion au Shelly',async()=>{await save({shelly:shellyData()});$('shellyPassword').value='';return api('/shelly/test','POST',{});});};
$('watchdog').onclick=e=>connectionAction(e.target,'Installation du watchdog Shelly',async()=>{await save({shelly:shellyData()});$('shellyPassword').value='';return api('/shelly/watchdog','POST',{});});
$('activate').onclick=e=>action(e.target,async()=>{await save({shelly:{enabled:$('shellyEnabled').checked}});message($('shellyEnabled').checked?'Régulation Shelly activée.':'Régulation Shelly désactivée.');});
async function saveMqtt(){await save({mqtt:mqttData()});$('mqttPassword').value='';previewTopics();}
$('mqttForm').onsubmit=e=>{e.preventDefault();if($('mqttEnabled').checked)connectionAction(e.submitter,'Connexion au serveur MQTT',async()=>{await saveMqtt();return api('/mqtt/test','POST',{});});else action(e.submitter,saveMqtt);};
$('testMqtt').onclick=e=>connectionAction(e.target,'Test du serveur MQTT',async()=>{await saveMqtt();return api('/mqtt/test','POST',{});});
$('setpointForm').onsubmit=e=>{e.preventDefault();action(e.submitter,async()=>{await api('/setpoint','PUT',{setpoint:Number($('setpoint').value)});message('Consigne transmise au thermostat.');});};
$('heatOn').onclick=e=>action(e.target,async()=>{await api('/heating','PUT',{enabled:true});message('Radiateur allumé.');await poll();});
$('heatOff').onclick=e=>action(e.target,async()=>{await api('/heating','PUT',{enabled:false});message('Radiateur éteint.');await poll();});
$('close').onclick=e=>action(e.target,async()=>{await api('/connection/close','POST',{});token='';$('dashboard').hidden=true;$('login').hidden=false;if(typeof clearMatterPairing==='function')clearMatterPairing();});
function status(id,value){const labels={disabled:'Désactivée',offline:'Hors ligne',waiting:'En attente',cached:'À actualiser',idle:'Non configuré',pending:'En cours',connecting:'Connexion…',connected:'Connecté',ready:'Réseaux disponibles',error:'À vérifier'};text(id,id==='weatherState'&&value==='ready'?'À jour':labels[value]||value);$(id).className='status '+value;}
async function poll(){
 if(!token||polling||operationRunning)return;polling=true;
 try{
  const s=await api('/status');await renderMatter(s.matter);text('temperature',s.temperature==null?'—':s.temperature.toLocaleString('fr-FR')+' °C');text('humidity',s.humidity==null?'—':Math.round(s.humidity)+' %');text('currentSetpoint',s.setpoint.toLocaleString('fr-FR')+' °C');text('heating',s.heating_enabled===false?'Éteint (manuel)':s.manual_heating?'Allumé (manuel)':s.heating_requested?'Demandé':s.sensor_online?'En attente':'Repli Confort');text('remaining',Math.ceil(s.remaining_seconds/60)+' min');
  for(const k of ['wifi','shelly','mqtt']){status(k+'State',s[k].state);text(k+'Detail',s[k].detail);}
  text('localAddress',s.wifi.state==='connected'&&s.wifi.ip?'Connecté à '+s.wifi.ssid+' · '+(s.wifi.hostname?'http://'+s.wifi.hostname+'.local · ':'')+'IP : '+s.wifi.ip:'Le portail reste disponible à 192.168.4.1 pendant la configuration.');
  const connected=s.wifi.state==='connected'&&Boolean(s.wifi.ssid);$('wifiConnected').hidden=!connected;
  if(connected){text('connectedSsid','Réseau : '+s.wifi.ssid);text('connectedHostname','Adresse locale : '+(s.wifi.hostname?'http://'+s.wifi.hostname+'.local':'en cours de préparation'));}
  const forecast=s.weather;status('weatherState',forecast.state);text('weatherDetail',forecast.detail||'');text('weatherForecast',forecast.available?forecast.city+' · '+forecast.description+' · '+Number(forecast.temperature).toFixed(1)+' °C'+(forecast.stale?' · Dernière météo reçue':''):'');
  renderNetworks(await api('/wifi/networks'));
  if(weatherSearchStarted||!$('weather').hidden)renderWeatherLocations(await api('/weather/locations'));
  const log=await api('/logs');$('logs').replaceChildren(...log.logs.map(line=>{const li=document.createElement('li');li.textContent=line;return li;}));
 }catch(e){message(e.message,true);if(scanStarted&&Date.now()-scanStarted>20000){scanBusy(false);text('scanProgress','Connexion interrompue. Rejoignez le Wi-Fi du thermostat et réessayez.');}}finally{polling=false;}
}
api('/public').then(p=>{text('environment',p.simulated?'SIMULATION · Wi-Fi fictif':'Configuration locale · ESP32');$('simulationOption').hidden=!p.simulated;if(!p.simulated)$('simulateShelly').checked=false;}).catch(e=>text('loginError',e.message));setInterval(poll,1500);

let matterQrUrl='',matterQrLoading=false;
function clearMatterPairing(){if(matterQrUrl){URL.revokeObjectURL(matterQrUrl);matterQrUrl='';}$('matterQr').removeAttribute('src');text('matterCode','');$('matterPairing').hidden=true;}
async function renderMatter(m){
 $('tab-matter').hidden=!m?.supported;if(!m?.supported){clearMatterPairing();return;}
 text('matterState',m.window_open?'Appairage ouvert':m.commissioned?'Associé':m.started?'Prêt':'En attente');text('matterDetail',m.detail||'');
 text('matterMemory',m.started?'RAM interne libre : '+Math.round(m.free_internal/1024)+' Ko · plus grand bloc : '+Math.round(m.largest_internal/1024)+' Ko':'');
 $('matterOpen').disabled=!m.started||m.window_open;$('matterClose').disabled=!m.window_open;
 if(!m.window_open){clearMatterPairing();return;}
 if(matterQrUrl||matterQrLoading)return;matterQrLoading=true;
 try{const p=await api('/matter/pairing');text('matterCode',p.manual_code);if(p.qr_svg){matterQrUrl=URL.createObjectURL(new Blob([p.qr_svg],{type:'image/svg+xml'}));$('matterQr').src=matterQrUrl;}$('matterPairing').hidden=false;}catch(e){text('matterDetail',e.message);}finally{matterQrLoading=false;}
}
$('matterOpen').onclick=e=>connectionAction(e.target,'Appairage Matter',()=>api('/matter/open','POST',{}));
$('matterClose').onclick=e=>connectionAction(e.target,'Fermeture de l’appairage Matter',()=>api('/matter/close','POST',{}));
