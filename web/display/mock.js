// Demo der Einstellungsseite: statt der Uhr antwortet der Browser, das Bild zeichnet der Code der Firmware (s3.wasm)
window.DEMO = true;
(function () {
  var real = window.fetch, t0 = Date.now(), ex = null, nets = ['FRITZ!Box Demo'], appass = 0, host = 'scope-clock-s3', scanAt = 0, log = [];
  var DEF = { lay: [0, 0, 2, 0], dial: [0, 0, 4, 0], tint: [0, 0, 4, 0], flip: [0, 0, 1, 0], bright: [70, 5, 100, 70], lang: [0, 0, 1, 0], zone: [-1, 0, 99, 0] }, p = JSON.parse(JSON.stringify(DEF));
  var found = [['FRITZ!Box Demo', -52, 0], ['Werkstatt', -67, 0], ['Gast', -74, 1]];
  if (/[?&]lang=en/.test(location.search)) { p.lang[0] = 1; }
  function note(t) { log.push('+' + Math.round((Date.now() - t0) / 1000) + ' s  ' + t); }
  note('Oszi-Uhr (Demo) gestartet'); note('Verbunden: http://scope-clock-s3-1.local oder http://192.168.178.42');
  // Uhrzeit in der gewählten Zeitzone, am Anfang die des Browsers
  function now() {
    var n = new Date(), q = {};
    try {
      new Intl.DateTimeFormat('en-GB', { timeZone: ZONES[p.zone[0]].id, year: 'numeric', month: 'numeric', day: 'numeric', hour: 'numeric', minute: 'numeric', second: 'numeric', hourCycle: 'h23' })
        .formatToParts(n).forEach(function (x) { q[x.type] = +x.value; });
      return [q.year, q.month, q.day, q.hour, q.minute, q.second];
    } catch (e) { return [n.getFullYear(), n.getMonth() + 1, n.getDate(), n.getHours(), n.getMinutes(), n.getSeconds()]; }
  }
  function draw() {
    if (!ex || !window.paint) { return; }
    var up = p.lay[0] === 2, w = up ? 170 : 320, h = up ? 320 : 170;
    ex.set(p.lay[0], p.dial[0], p.tint[0], p.lang[0]);
    var at = ex.render.apply(null, now());
    window.paint(new ImageData(new Uint8ClampedArray(ex.memory.buffer, at, w * h * 4).slice(), w, h), up, p.flip[0]);
    document.getElementById('lcd').style.filter = 'brightness(' + (0.4 + 0.6 * p.bright[0] / 70) + ')';
  }
  real('s3.wasm').then(function (r) { return r.arrayBuffer(); }).then(function (b) { return WebAssembly.instantiate(b, {}); }).then(function (w) {
    ex = w.instance.exports; if (ex._initialize) { ex._initialize(); }
    var last = -1;
    setInterval(function () { var s = new Date().getSeconds(); if (s !== last && !document.hidden) { last = s; draw(); } }, 50);
  });
  function config() { return { p: p, host: host }; }
  function answer(path, d) {
    if (p.zone[0] < 0) { p.zone[0] = (browserZone() || ZONES[0]).i; p.zone[2] = ZONES.length - 1; }
    if (path === '/api/config' || path === '/api/time') {
      Object.keys(p).forEach(function (k) { if (d.has(k)) { p[k][0] = Math.min(p[k][2], Math.max(p[k][1], +d.get(k))); } });
      draw(); return config();
    }
    if (path === '/api/press') {
      var key = d.get('key') === 'key', long = d.get('long') === '1', k = key ? (long ? 'dial' : 'lay') : (long ? 'flip' : 'tint');
      p[k][0] = (p[k][0] + 1) % (p[k][2] + 1); draw(); return config();
    }
    if (path === '/api/defaults') { Object.keys(p).forEach(function (k) { if (k !== 'lang' && k !== 'zone') { p[k][0] = DEF[k][3]; } }); note('Einstellungen auf Standard'); draw(); return config(); }
    if (path === '/api/status') {
      var on = nets.length > 0;
      return { base: host, host: host + '-1', boards: [], online: +on, ssid: nets[0] || '', ip: on ? '192.168.178.42' : '', rssi: on ? -52 : 0, ap: +!on, appass: appass,
               src: 2, heap: 196, up: Math.round((Date.now() - t0) / 1000) + 5400, v: 'Demo', time: now().slice(3, 5).map(function (n) { return String(n).padStart(2, '0'); }).join(':'), nets: nets };
    }
    if (path === '/api/log') { return log.join('\n') + '\n'; }
    if (path === '/api/restart' || path === '/api/reset') { setTimeout(function () { location.reload(); }, 1200); return { r: 'ok' }; }
    if (path === '/api/scan') { scanAt = Date.now(); return { running: 1 }; }
    if (path === '/api/scan?poll') { return Date.now() - scanAt < 1500 ? { running: 1 } : { running: 0, networks: found.map(function (f) { return { ssid: f[0], rssi: f[1], open: f[2] }; }) }; }
    if (path === '/api/wifi') { var s = d.get('ssid'); if (nets.indexOf(s) < 0) { if (nets.length >= 8) { return { r: 'full' }; } nets.push(s); } note('Netz gespeichert: ' + s); return { r: 'ok' }; }
    if (path === '/api/wifi/delete') { nets = nets.filter(function (n) { return n !== d.get('ssid'); }); return { r: 'ok' }; }
    if (path === '/api/host') { if (!/^[a-z0-9]([a-z0-9-]{0,30}[a-z0-9])?$/i.test(d.get('name'))) { return { r: 'badname' }; } host = d.get('name').toLowerCase(); return { r: 'ok' }; }
    if (path === '/api/appass') { appass = d.get('pw') ? 1 : 0; return { r: 'ok' }; }
    return { r: 'notfound' };
  }
  window.fetch = function (url, opt) {
    if (String(url).indexOf('/api/') !== 0) { return real.apply(this, arguments); }
    var a = answer(url, (opt && opt.body) || new URLSearchParams());
    return Promise.resolve(new Response(typeof a === 'string' ? a : JSON.stringify(a), { headers: { 'Content-Type': 'application/json' } }));
  };
})();
