const widget=document.querySelector('#widget');
const details=document.querySelector('#details');
const cpuHistory=[];
function sendNative(message){window.chrome?.webview?.postMessage(message)}
function toggleDetails(){sendNative({type:'toggle'})}
function colorFor(value){return value>=85?'var(--danger)':value>=65?'var(--warn)':'var(--mint)'}
const menu=document.querySelector('#popup-menu');
document.querySelector('#menu-button').addEventListener('click',event=>{event.stopPropagation();menu.classList.toggle('hidden')});
document.querySelector('#autostart').addEventListener('click',()=>sendNative({type:document.querySelector('#autostart').dataset.enabled==='true'?'autostart_off':'autostart_on'}));
document.querySelector('#minimize').addEventListener('click',()=>{menu.classList.add('hidden');sendNative({type:'mini'})});
document.querySelector('#mini').addEventListener('click',()=>sendNative({type:'restore'}));
widget.addEventListener('click',toggleDetails);
document.querySelector('#close').addEventListener('click',toggleDetails);
window.chrome?.webview?.addEventListener('message',event=>{
  const message=event.data;
  if(message.type==='open'){widget.classList.add('hidden');details.classList.remove('hidden')}
  if(message.type==='close'){details.classList.add('hidden');widget.classList.remove('hidden')}
  if(message.type==='mini'){widget.classList.add('hidden');document.querySelector('#mini').classList.remove('hidden')}
  if(message.type==='restore'){widget.classList.remove('hidden');document.querySelector('#mini').classList.add('hidden')}
  if(message.type==='autostart'){
    const button=document.querySelector('#autostart');
    button.dataset.enabled=message.enabled;
    button.textContent=`Запуск із Windows: ${message.enabled?'увімкнено':'вимкнено'}`;
  }
  if(message.type==='metrics')renderMetrics(message);
});

function renderMetrics(m){
    const cpu=Math.round(m.cpu_percent);
    cpuHistory.push(cpu);
    if(cpuHistory.length>60)cpuHistory.shift();
    const used=m.memory_used_gb.toFixed(1);
    const total=m.memory_total_gb.toFixed(1);
    const gpuUsed=m.nvidia_gpu_available?m.nvidia_vram_used_gb:null;
    const gpuTotal=m.nvidia_gpu_available?m.nvidia_vram_total_gb:0;
    const gpuPercent=gpuUsed===null||!gpuTotal?null:Math.min(100,gpuUsed/gpuTotal*100);
    const fpsValue=m.fps_available?Math.round(m.fps):null;
    document.querySelector('#cpu').innerHTML=`${cpu}<small>%</small>`;
    document.querySelector('#gpu').innerHTML=gpuUsed===null?'—':`${gpuUsed.toFixed(1)}<small> / ${gpuTotal.toFixed(0)} GB</small>`;
    document.querySelector('#fps').innerHTML=`${fpsValue===null?'—':fpsValue}<small> FPS</small>`;
    document.querySelector('#ram-used').textContent=used;
    document.querySelector('#ram-total').textContent=total;
    document.querySelector('#detail-cpu').textContent=`${cpu}%`;
    document.querySelector('#detail-gpu').textContent=gpuUsed===null?'—':`${gpuUsed.toFixed(1)} / ${gpuTotal.toFixed(0)} GB`;
    document.querySelector('#detail-fps').textContent=fpsValue===null?'—':`${fpsValue} FPS`;
    document.querySelector('#detail-ram').textContent=used;
    document.querySelector('#detail-total').textContent=total;
    const ramPercent=Math.min(100,m.memory_used_gb/m.memory_total_gb*100);
    document.querySelector('#cpu-bar').style.width=`${cpu}%`;
    document.querySelector('#cpu-card').style.setProperty('--load-color',colorFor(cpu));
    document.querySelector('#gpu-bar').style.width=`${gpuPercent??0}%`;
    document.querySelector('#gpu-card').style.setProperty('--load-color',gpuPercent===null?'var(--muted)':colorFor(gpuPercent));
    document.querySelector('#ram-bar').style.width=`${ramPercent}%`;
    document.querySelector('#ram-card').style.setProperty('--load-color',colorFor(ramPercent));
    document.querySelector('#fps-status').textContent=fpsValue===null?'Запусти гру':'Активне вікно';
    const points=cpuHistory.map((value,index)=>`${cpuHistory.length===1?540:index*540/(cpuHistory.length-1)},${120-value}`);
    const linePath=`M${points.join(' L')}`;
    document.querySelector('#cpu-line').setAttribute('d',linePath);
    document.querySelector('#cpu-area').setAttribute('d',`${linePath} L540,130 L0,130 Z`);
}
sendNative({type:'metrics'});
sendNative({type:'ready'});
