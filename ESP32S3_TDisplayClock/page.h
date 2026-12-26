// Einrichtungsseite der Uhr, im Setup-WLAN und im Heimnetz. Sprache wie der Browser.
#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Scope Clock S3</title><style>
:root{color-scheme:light dark;--bg:#f2f2f5;--card:#fff;--fg:#000;--mute:#38383d;--line:#d5d5dc;--acc:#0a7d44;--accfg:#fff}
@media(prefers-color-scheme:dark){:root{--bg:#050805;--card:#1c1c1e;--fg:#fff;--mute:#d0d0d6;--line:#3a3a3d;--acc:#30d158;--accfg:#000}}
*{box-sizing:border-box}body{margin:0 auto;max-width:560px;padding:20px 16px 90px;background:var(--bg);color:var(--fg);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
h1{font-size:22px;margin:0 0 12px}h2{font-size:18px;margin:22px 0 8px}section{background:var(--card);border:1px solid var(--line);border-radius:4px;padding:14px 16px}
label{display:block;margin:10px 0 4px}small{display:block;margin-top:6px;color:var(--mute);font-size:14px}
input,button{font:inherit;min-height:44px;border-radius:4px;border:1px solid var(--line)}input{width:100%;padding:0 10px;background:var(--bg);color:var(--fg)}
button{padding:0 14px;background:var(--bg);color:var(--fg);cursor:pointer}button.p{width:100%;margin-top:12px;background:var(--acc);color:var(--accfg);border-color:var(--acc);font-weight:600}
ul{list-style:none;margin:0;padding:0}li{display:flex;justify-content:space-between;align-items:center;gap:8px;min-height:48px;border-bottom:1px solid var(--line)}li:last-child{border:0}
li button{flex:none}li.t{cursor:pointer}form+form{margin-top:18px;padding-top:8px;border-top:1px solid var(--line)}a{color:var(--acc)}
.r{display:flex;gap:8px}.r input{flex:1;min-width:0}#m{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);max-width:90vw;padding:10px 16px;border-radius:4px;background:var(--fg);color:var(--bg)}#m:empty{display:none}
</style></head><body><h1>Scope Clock S3</h1><section id="st"></section>
<h2 data-e="Wi-Fi">WLAN</h2><section>
<b data-e="Saved networks">Gespeicherte Netze</b><ul id="nets"></ul>
<button type="button" id="scan" data-e="Search networks">Netze suchen</button><ul id="found"></ul>
<form id="fn"><label for="ssid" data-e="Network name (SSID)">Netzwerkname (SSID)</label><input id="ssid" maxlength="32" autocapitalize="none" autocorrect="off" spellcheck="false" required>
<label for="pw" data-e="Password">Passwort</label><input id="pw" type="password" maxlength="63"><small data-e="Leave empty for open networks. Up to 8 networks, the clock uses the strongest.">Für offene Netze leer lassen. Bis zu 8 Netze, die Uhr nimmt das stärkste.</small>
<button class="p" data-e="Save network and connect">Netz speichern und verbinden</button></form>
<form id="fa"><label for="ap"><span data-e="Password of the setup Wi-Fi">Passwort des Setup-WLANs</span> – <b id="as"></b></label><div class="r"><input id="ap" type="password" maxlength="63" autocomplete="new-password"><button data-e="Save">Speichern</button></div>
<small data-e="8–63 characters, save empty = open. Applies the next time it opens. Forgotten? Hold both buttons for 5 s, that erases all networks and the password.">8–63 Zeichen, leer speichern = offen. Gilt ab dem nächsten Öffnen. Vergessen? Beide Taster 5 s halten, das löscht alle Netze und das Passwort.</small></form>
<form id="fh"><label for="host" data-e="Name in the network">Name im Netz</label><div class="r"><input id="host" maxlength="32" autocapitalize="none" autocorrect="off" spellcheck="false" required><button data-e="Save">Speichern</button></div>
<small data-e="Letters, digits and hyphens. Several clocks on the same network number themselves: the first is called …-1.local, the next -2. The first one also answers to the name without a number.">Buchstaben, Ziffern und Bindestrich. Mehrere Uhren im selben Netz nummerieren sich selbst: Die erste heißt …-1.local, die nächste -2. Auf den Namen ohne Nummer hört die erste.</small></form></section><div id="m" role="status"></div>
<script>
const $=i=>document.getElementById(i),en=!/^de/i.test(navigator.language||''),T=(d,e)=>en?e:d,esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
if(en){document.documentElement.lang='en';document.querySelectorAll('[data-e]').forEach(e=>e.textContent=e.dataset.e)}
const M={ok:['Gespeichert','Saved'],invalid:['Name 1–32 Zeichen, Passwort leer oder 8–63 Zeichen','Name 1–32 characters, password empty or 8–63 characters'],full:['Schon 8 Netze gespeichert, bitte erst eins löschen','8 networks saved already, please delete one first'],badname:['Nur Buchstaben, Ziffern und Bindestrich','Letters, digits and hyphens only']};
let mt;function note(k){const x=M[k]||['Keine Antwort von der Uhr','No answer from the clock'];$('m').textContent=T(...x);clearTimeout(mt);mt=setTimeout(()=>$('m').textContent='',4000)}
async function post(u,d){let r='';try{r=(await(await fetch(u,{method:'POST',body:new URLSearchParams(d)})).json()).r}catch(e){}note(r);status();return r==='ok'}
async function status(){let s;try{s=await(await fetch('/api/status')).json()}catch(e){return}
$('st').innerHTML=(s.online?T('Verbunden mit ','Connected to ')+'<b>'+esc(s.ssid)+'</b> ('+s.rssi+' dBm)<br><b>http://'+esc(s.host)+'.local</b><br>http://'+esc(s.ip):T('Nicht mit einem Netz verbunden','Not connected to a network'))+(s.boards.length?'<br>'+T('Weitere Uhren: ','Other clocks: ')+s.boards.map(b=>'<a href="http://'+esc(b[1])+'/">'+esc(b[0])+'</a>').join(', '):'')+'<small>Firmware '+esc(s.v)+'</small>';
$('as').textContent=s.appass?T('gesetzt','set'):T('offen','open');if(document.activeElement!==$('host'))$('host').value=s.base;
const u=$('nets');u.innerHTML=s.nets.length?'':'<li>'+T('Noch keins','None yet')+'</li>';s.nets.forEach(n=>{const l=document.createElement('li'),b=document.createElement('button');l.append(n);b.type='button';b.textContent=T('Löschen','Delete');b.onclick=()=>{if(confirm(T('„'+n+'“ löschen?','Delete “'+n+'”?')))post('/api/wifi/delete',{ssid:n})};l.append(b);u.append(l)})}
$('scan').onclick=async()=>{$('scan').disabled=true;const u=$('found');u.innerHTML='<li>'+T('Suche läuft …','Searching …')+'</li>';let r=null;try{r=await(await fetch('/api/scan')).json();for(let i=0;r.running&&i<25;i++){await new Promise(f=>setTimeout(f,700));r=await(await fetch('/api/scan?poll')).json()}}catch(e){}
u.innerHTML=r&&r.networks&&r.networks.length?'':'<li>'+T('Keine Netze gefunden','No networks found')+'</li>';((r&&r.networks)||[]).sort((a,b)=>b.rssi-a.rssi).forEach(n=>{const l=document.createElement('li');l.className='t';l.tabIndex=0;l.innerHTML=esc(n.ssid)+'<span>'+n.rssi+' dBm</span>';l.onclick=()=>{$('ssid').value=n.ssid;$('pw').focus()};l.onkeydown=e=>{if(e.key==='Enter')l.click()};u.append(l)});$('scan').disabled=false};
$('fn').onsubmit=async e=>{e.preventDefault();if(await post('/api/wifi',{ssid:$('ssid').value.trim(),pw:$('pw').value})){$('ssid').value='';$('pw').value=''}};
$('fa').onsubmit=async e=>{e.preventDefault();if(await post('/api/appass',{pw:$('ap').value}))$('ap').value=''};
$('fh').onsubmit=e=>{e.preventDefault();$('host').blur();post('/api/host',{name:$('host').value.trim()})};
status();setInterval(status,4000);
</script></body></html>)HTML";
