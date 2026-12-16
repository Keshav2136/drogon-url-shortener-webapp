#pragma once
// Embedded web UI: a single HTML page (inline CSS/JS) served by Drogon
// at GET /. The page calls the existing JSON API with fetch(); the API
// endpoints are unchanged. No external assets, so no static-file setup.
namespace webui {
inline const char* indexHtml() {
    return R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>URL Shortener</title>
<style>*{box-sizing:border-box}body{font-family:system-ui,sans-serif;max-width:860px;margin:2rem auto;padding:0 1rem;color:#1a1a2e;background:#f7f7fa}h1{margin-bottom:.2rem}.sub{color:#555;margin-top:0}form,.card{background:#fff;border:1px solid #ddd;border-radius:10px;padding:1rem;margin:1rem 0}label{display:block;font-size:.85rem;font-weight:600;margin:.6rem 0 .2rem}input,textarea,select{width:100%;padding:.55rem;border:1px solid #bbb;border-radius:6px;font:inherit}button{background:#2456c8;color:#fff;border:0;border-radius:6px;padding:.55rem 1rem;cursor:pointer;margin:.6rem .4rem 0 0}button.secondary{background:#e8eaf2;color:#1a1a2e}button.danger{background:#b3261e}.row{display:flex;gap:.6rem;flex-wrap:wrap}.row>*{flex:1}.meta{color:#666;font-size:.85rem}#msg{min-height:1.2em;color:#2456c8}code{background:#eef;padding:.1rem .3rem;border-radius:4px}table{width:100%;border-collapse:collapse}td,th{padding:.45rem;border-bottom:1px solid #eee;text-align:left}</style></head><body><h1>URL Shortener</h1><p class="sub">Web UI over the JSON API at <code>/urls</code>; short links redirect via <code>/r/{code}</code>.</p>
<p id="msg" role="status"></p><form id="f"><label>Long URL<input id="url" type="url" required placeholder="https://example.com/page"></label>
<label>Custom alias (optional)<input id="alias" maxlength="32" pattern="[A-Za-z0-9_-]*"></label>
<button type="submit">Shorten</button></form><div id="list"></div><script>const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));const msg=t=>document.getElementById('msg').textContent=t;async function api(p,o){o=o||{};o.headers=Object.assign({},o.headers);const k=localStorage.getItem('appApiKey');if(k)o.headers['X-Api-Key']=k;const r=await fetch(p,o);if(r.status===401){const entered=prompt('API key required');if(entered){localStorage.setItem('appApiKey',entered);return api(p,o);}}const d=await r.json().catch(()=>({}));if(!r.ok)throw new Error(d.error||('HTTP '+r.status));return d;}async function load(){const items=await api('/urls');
list.innerHTML=items.map(s=>`<div class="card"><a href="/r/${encodeURIComponent(s.code)}">/r/${esc(s.code)}</a>
<span class="meta">${s.clicks} clicks</span><p>${esc(s.url)}</p>
<button class="secondary" onclick="copyLink('${esc(s.code)}')">Copy short link</button>
<button class="danger" onclick="del('${esc(s.code)}')">Delete</button></div>`).join('')||'<p>No links yet.</p>';}
window.copyLink=async code=>{await navigator.clipboard.writeText(location.origin+'/r/'+code);msg('Copied '+location.origin+'/r/'+code);};
window.del=async code=>{try{await api('/urls/'+encodeURIComponent(code),{method:'DELETE'});msg('Deleted');load();}catch(e){msg(e.message);}};
f.onsubmit=async e=>{e.preventDefault();try{const s=await api('/urls',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({url:url.value,alias:alias.value})});f.reset();msg('Created /r/'+s.code);load();}catch(err){msg(err.message);}};
load().catch(e=>msg(e.message));</script></body></html>)HTML";
}
}  // namespace webui
