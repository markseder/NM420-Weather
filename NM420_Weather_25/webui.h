const char ui[] PROGMEM = R"NMUI(<!doctype html><html lang=ru><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>NM420 · ECO</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:680px;padding:20px 14px 50px;background:#0b1924;color:#eff6fb;font:16px system-ui}header,.row,nav{display:flex;align-items:center;gap:10px}header{justify-content:space-between}header select{width:85px}h1{font-size:25px;margin:.3em 0}h2{font-size:18px;margin:0 0 14px}.card{background:#162c3b;border-radius:18px;padding:16px;margin-top:15px}.row>*{flex:1;min-width:0}label,small,p{display:block;color:#b5cddd;font-size:14px}p{line-height:1.5;margin:10px 0}input,select,button,a{font:inherit;border:1px solid #3b5666;border-radius:10px;padding:11px;background:#102331;color:#fff;width:100%;margin:6px 0 10px}input[type=checkbox]{width:auto}button,a{text-align:center;display:block;background:#89e5cc;color:#122734;font-weight:650;text-decoration:none;cursor:pointer}b{display:block;font-size:26px;margin:4px 0;color:#83e7cf}.outside b,#outside{color:#ffbf80}#inside{color:#83e7cf}canvas{width:100%;height:205px;display:block;touch-action:pan-y}#notice{color:#ffda88}#save{padding:15px;margin-top:15px}button:disabled{opacity:.55}output{display:block;text-align:center;margin:4px 0 14px;font-size:14px}#status{font-size:13px;color:#a4c9db}summary{font-weight:650;margin-bottom:8px;cursor:pointer} #legend{font-size:14px;text-align:center}input,select{font-size:16px}
</style>
<header><div><small>NM420  /  ECO 2.5</small><h1 id=title>Метеостанция</h1></div><select id=lang name=lang form=settings aria-label=Language><option value=ru>RU</option><option value=en>EN</option></select></header>
<div id=status></div>
<div class="card row"><div><small data-t="Комната|Room"></small><b id=t>—</b><small id=r></small></div><div class=outside><small data-t="Улица|Outside"></small><b id=u>—</b><small id=h></small></div></div>
<section class=card>
<h2 data-t="История|History"></h2>
<div class=row><select id=metric aria-label=Metric><option data-t="Температура|Temperature" value=0></option><option data-t="Влажность|Humidity" value=2></option></select>
<select id=period aria-label=Period><option value=6 data-t="6 часов|6 hours"></option><option selected value=24 data-t="24 часа|24 hours"></option><option value=72 data-t="3 дня|3 days"></option><option value=192 data-t="Вся история|All records"></option></select></div>
<div id=legend><span id=inside data-t="● Комната|● Room"></span>　<span id=outside data-t="● Улица|● Outside"></span></div>
<canvas id=chart></canvas><output id=read></output>
<small data-t="Проведи пальцем по графику для просмотра замеров.|Drag on the graph to inspect readings."></small>
<a href=/log.csv id=download download=NM420.csv data-t="Скачать историю CSV|Download CSV"></a>
<button type=button id=erase disabled style="background:transparent;color:#ffac98" data-t="Очистить историю|Clear history"></button>
<small id=result role=status></small></section>
<form id=settings>
<section class=card>
<h2 data-t="Место прогноза|Forecast location"></h2>
<label><span data-t="Название на экране|Display name"></span><input name=city maxlength=32 required></label>
<div class=row><label><span data-t="Широта|Latitude"></span><input name=lat type=number step=any min=-90 max=90 required></label><label><span data-t="Долгота|Longitude"></span><input name=lon type=number step=any min=-180 max=180 required></label></div>
<small data-t="Введи название и координаты. Прогноз и время определяются по координатам.|Enter a name and coordinates. Forecast and time zone use coordinates."></small></section>
<section class=card><h2 data-t="Датчики|Sensors"></h2>
<label><span data-t="Интервал измерений, мин|Sample interval, min"></span><select name=step><option>5</option><option>10</option><option>15</option><option>30</option><option>60</option></select></label>
<p data-t="Поправки прибавляются к новым показаниям. Влажность в процентных пунктах.|Offsets apply to new readings. Humidity in percentage points."></p>
<div class=row><label><span data-t="Комната °C|Room °C"></span><input type=number name=a0 min=-10 max=10 step=0.1 required></label><label><span data-t="Комната %|Room %"></span><input type=number name=a1 min=-30 max=30 step=0.1 required></label></div>
<div class=row><label><span data-t="Улица °C|Outside °C"></span><input type=number name=a2 min=-10 max=10 step=0.1 required></label><label><span data-t="Улица %|Outside %"></span><input type=number name=a3 min=-30 max=30 step=0.1 required></label></div></section>
<section class=card><h2 data-t="Домашний Wi-Fi · 2,4 ГГц|Home Wi-Fi · 2.4 GHz"></h2>
<label>SSID<input name=s maxlength=32 required></label>
<label><span data-t="Пароль|Password"></span><input name=p type=password minlength=8 maxlength=63 autocomplete=new-password></label>
<small data-t="Пустое поле сохранит пароль текущей сети.|Leave blank to keep the current network password."></small>
<label><input name=open type=checkbox> <span data-t="Сеть без пароля|Open network"></span></label></section>
<button id=save disabled data-t="Сохранить и перезапустить|Save and restart"></button>
<p id=notice role=status></p></form>
<script>
const $=id=>document.getElementById(id),form=$('settings'),field=k=>form.elements.namedItem(k),canvas=$('chart'),ctx=canvas.getContext('2d');
let data=[],cfg={},cursor=1;
const tr=(a,b)=>$('lang').value=='ru'?a:b;
const fmt=(n,unit)=>Number.isFinite(n)?n.toFixed(1)+unit:'—';
function translate(){
 document.documentElement.lang=$('lang').value;
 document.querySelectorAll('[data-t]').forEach(e=>e.textContent=tr(...e.dataset.t.split('|')));
 $('title').textContent=tr('Метеостанция','Weather station');
 $('status').textContent=(cfg.pct>=0?(cfg.v/1000).toFixed(2)+' V · ~'+cfg.pct+'% · ':'')+tr('Wi-Fi на 10 минут','10 min Wi-Fi session');
 draw()
}
function draw(){
 const w=canvas.clientWidth,H=205,d=devicePixelRatio||1,L=43,W=w-L-9;
 canvas.width=w*d;canvas.height=H*d;ctx.scale(d,d);ctx.font='12px system-ui';ctx.fillStyle='#b5cddd';
 if(!data.length){$('read').textContent=tr('Нет записей','No samples');return}
 let end=data[data.length-1][0],start=end-+$('period').value*3600000,rows=data.filter(a=>a[0]>=start),i=1+Number($('metric').value),unit=i==1?'°C':'%';
 let v=rows.flatMap(a=>a.slice(i,i+2)).filter(Number.isFinite);
 if(!v.length){$('read').textContent=tr('Нет данных','No data');return}
 let lo=Math.floor(Math.min(...v))-1,hi=Math.ceil(Math.max(...v))+1;
 const x=t=>L+W*(t-start)/(end-start),y=n=>10+160*(hi-n)/(hi-lo);
 for(let k=0;k<=4;k++){
 let n=lo+(hi-lo)*k/4;ctx.fillText(n.toFixed(1),0,y(n)+4);ctx.fillStyle='#355164';ctx.fillRect(L,y(n),W,1);ctx.fillStyle='#b5cddd'}
 function stamp(t){return new Date(t).toISOString().slice(5,16).replace('T',' ')}
 ctx.fillText(stamp(start),L,194);ctx.textAlign='right';ctx.fillText(stamp(end),w-4,194);ctx.textAlign='left';
 const at=start+cursor*(end-start),p=rows.reduce((a,b)=>Math.abs(a[0]-at)<Math.abs(b[0]-at)?a:b);
 ctx.fillRect(x(p[0]),8,1,164);
 for(let j=0;j<2;j++){
 ctx.strokeStyle=ctx.fillStyle=j?'#ffbf80':'#83e7cf';ctx.lineWidth=1.7;let prev=0;ctx.beginPath();
 for(let a of rows){let n=a[i+j];if(!Number.isFinite(n)){prev=0;continue}
 let X=x(a[0]),Y=y(n);if(prev&&a[0]-prev<=cfg.step*60000)ctx.lineTo(X,Y);else ctx.moveTo(X,Y);
 ctx.fillRect(X-1,Y-1,2,2);prev=a[0]}
 ctx.stroke();if(Number.isFinite(p[i+j])){ctx.beginPath();ctx.arc(x(p[0]),y(p[i+j]),4,0,7);ctx.fill()}
 }
 $('read').textContent=stamp(p[0])+'   ·   '+fmt(p[i],unit)+' / '+fmt(p[i+1],unit)
}
canvas.onpointermove=canvas.onpointerdown=e=>{cursor=Math.max(0,Math.min(1,(e.clientX-canvas.getBoundingClientRect().left-43)/(canvas.clientWidth-52)));draw()};
$('lang').onchange=translate;
$('period').onchange=$('metric').onchange=()=>{cursor=1;draw()};window.onresize=draw;
async function load(){
 translate();
 try{
 cfg=await (await fetch('/config')).json();
 for(let k of ['lang','city','lat','lon','step','s','a0','a1','a2','a3'])field(k).value=cfg[k];
 for(let k of ['t','u','r','h'])$(k).textContent=fmt(cfg[k],k=='t'||k=='u'?' °C':' %');
 $('save').disabled=false;translate();
 let res=await fetch('/log.csv');if(!res.ok){$('download').hidden=true;$('download').style.display='none';return}
 data=(await res.text()).trim().split(/\r?\n/).slice(1).filter(Boolean).map(line=>{let [ts,...v]=line.split(';');return [Date.parse(ts.replace(' ','T')+':00Z'),...v.map(x=>x===''?null:Number(x))]});$('erase').disabled=!data.length;draw()
 }catch(e){$('notice').textContent=tr('Проверь подключение к NM420-Setup','Check NM420-Setup connection')}
}
$('erase').onclick=async()=>{
 if(!confirm(tr('Удалить все записи обоих датчиков и сбросить мин/макс? Отменить это нельзя.','Delete all readings from both sensors and reset min/max? This cannot be undone.')))return;
 $('erase').disabled=true;
 try{
  let res=await fetch('/clear',{method:'POST',body:new URLSearchParams({confirm:'CLEAR',key:cfg.key})});
  if(!res.ok)throw Error();
  data=[];draw();$('download').style.display='none';
  $('result').textContent=tr('История очищена. Настройки сохранены.','History cleared. Settings preserved.');
 }catch(e){$('result').textContent=tr('Ошибка очистки. Проверь журнал.','Clear failed. Check the log.');$('erase').disabled=false}
};
form.onsubmit=async e=>{
 e.preventDefault();$('save').disabled=true;
 try{let res=await fetch('/save',{method:'POST',body:new URLSearchParams(new FormData(form))});
 if(!res.ok)throw Error();$('notice').textContent=tr('Сохранено. Перезапуск…','Saved. Restarting…')}
 catch(e){$('save').disabled=false;$('notice').textContent=tr('Проверь сеть и значения полей','Check network and field values')}
};
load();
</script></html>
)NMUI";