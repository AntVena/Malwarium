#include "core/app/device_pages.h"

#include "core/app/pedia_requests.h"
#include "core/net/update_source.h"
#include "tunables.h"  // kHackerTagMax

namespace mal {

namespace {

// Everything is inline: nothing else on a card-less device could serve a stylesheet.
constexpr const char* kHead = R"html(<!DOCTYPE html><html><head><meta charset='utf-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<style>
body{background:#0a0f0a;color:#39ff14;font-family:monospace;margin:0;padding:1.5rem;line-height:1.6}
.wrap{max-width:30rem;margin:0 auto}
h1{font-size:1.2rem;letter-spacing:.2em;border-bottom:1px solid #1e5c1e;padding-bottom:.5rem}
label,.label{display:block;margin:1rem 0 .3rem;font-size:.8rem;letter-spacing:.15em;color:#1e8c1e}
select,input,button{width:100%;box-sizing:border-box;padding:.7rem;font-family:monospace;
font-size:1rem;background:#0f1a0f;color:#39ff14;border:1px solid #1e5c1e;border-radius:2px}
button{margin-top:1.2rem;background:#1e5c1e;cursor:pointer}
a{color:#39ff14}
.msg{margin-top:1rem}
.msg:empty{display:none}
.value{font-size:1.5rem}
.hint{color:#1e8c1e;font-size:.75rem;margin-top:1.5rem}
</style>)html";

constexpr const char* kNetworkForm = R"html(
<p>Pick your home Wi-Fi and enter its password. The habitat only uses it to check for updates.</p>
<label for='ssid'>NETWORK</label>
<select id='ssid'><option value=''>scanning...</option></select>
<label for='pass'>PASSWORD</label>
<input id='pass' type='password' autocomplete='off' maxlength=')html";

constexpr const char* kTagForm = R"html('>
<button id='go'>SAVE NETWORK</button>
<div class='msg' id='msg'></div>
<label for='tag'>HACKERTAG (A-Z 0-9 _)</label>
<input id='tag' autocomplete='off' maxlength=')html";

constexpr const char* kTagButton = R"html('>
<button id='gotag'>SAVE HACKERTAG</button>
<div class='msg' id='tagmsg'></div>)html";

constexpr const char* kUpdateForm = R"html(
<label for='url'>UPDATE SOURCE</label>
<input id='url' type='url' autocomplete='off' spellcheck='false' maxlength=')html";

constexpr const char* kUpdateButton = R"html('>
<button id='gourl'>SAVE UPDATE SOURCE</button>
<div class='msg' id='urlmsg'></div>
<div class='hint'>Full http:// or https:// address. Leave it empty and save to go back to the
built-in one.</div>)html";

constexpr const char* kNoUpdateUrl = "https://.../manifest.json";

// `save` posts one form and shows the device's own words for a refusal, so each rule is
// stated once, where it is enforced.
constexpr const char* kSetupScript = R"html(
<div class='hint'>Saving does not connect. Finish here, then run CHECK NOW on the habitat's
UPDATES screen.</div>
</div><script>
function id(x){return document.getElementById(x)}
function save(msg,path,type,body,done){
  msg.textContent='Saving...';
  fetch(path,{method:'POST',headers:{'Content-Type':type},body:body}).then(function(r){
    return r.text().then(function(t){msg.textContent=r.ok?done(t):'Not saved: '+t+'.'})
  }).catch(function(){msg.textContent='Could not reach the habitat.'});
}
var form='application/x-www-form-urlencoded',sel=id('ssid');
function scan(){
  fetch('/api/networks').then(function(r){return r.json()}).then(function(d){
    if(d.scanning){setTimeout(scan,1200);return}
    sel.innerHTML=d.networks.length?'':'<option value="">no networks found</option>';
    d.networks.forEach(function(n){
      var o=document.createElement('option');
      o.value=n.ssid;o.dataset.open=n.open?1:'';
      o.textContent=n.ssid+' ('+n.rssi+'dBm)'+(n.open?' open':'');
      sel.appendChild(o);
    });
  }).catch(function(){setTimeout(scan,2000)});
}
scan();
id('go').onclick=function(){
  var m=id('msg'),s=sel.value,open=s&&sel.options[sel.selectedIndex].dataset.open;
  var p=open?'':id('pass').value;
  if(!s){m.textContent='Pick a network first.';return}
  if(!open&&!p){m.textContent='That network needs its password.';return}
  save(m,'/api/wifi',form,'ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent(p),
    function(){id('pass').value='';return 'Saved. You can close this page.'});
};
id('gotag').onclick=function(){
  var m=id('tagmsg'),t=id('tag').value.trim().toUpperCase();
  if(!t){m.textContent='Type a tag first.';return}
  save(m,'/api/tag','application/json',JSON.stringify({tag:t}),
    function(){return 'Tag set to '+t+'.'});
};)html";

constexpr const char* kUpdateScript = R"html(
id('gourl').onclick=function(){
  var i=id('url');
  save(id('urlmsg'),'/api/update-source',form,'url='+encodeURIComponent(i.value.trim()),
    function(u){
      i.value='';i.placeholder=u||')html";

constexpr const char* kUpdateScriptEnd = R"html(';
      return u?'Now checking '+u:'Cleared. This build has no built-in address.';
    });
};)html";

std::string pageTop(const char* name) {
    std::string p;
    p.reserve(6000);   // the longer of the two, taken once
    p += kHead;
    p += "<title>Malwarium :: ";
    p += name;
    p += "</title></head><body><div class='wrap'><h1>MALWARIUM // ";
    p += name;
    p += "</h1>";
    return p;
}

void labelled(std::string& p, const char* label, const char* value) {
    p += "<div class='label'>";
    p += label;
    p += "</div><div class='value'>";
    p += htmlEscape(value);
    p += "</div>";
}

}  // namespace

std::string setupPage(const char* updateUrl) {
    std::string p = pageTop("SETUP");
    p += kNetworkForm;
    p += std::to_string(kPassphraseMax);
    p += kTagForm;
    p += std::to_string(kHackerTagMax);
    p += kTagButton;
    if (updateUrl) {
        p += kUpdateForm;
        p += std::to_string(kUpdateUrlCap - 1);
        p += "' placeholder='";
        p += htmlEscape(updateUrl[0] ? updateUrl : kNoUpdateUrl);
        p += kUpdateButton;
    }
    p += kSetupScript;
    if (updateUrl) {
        p += kUpdateScript;
        p += kNoUpdateUrl;
        p += kUpdateScriptEnd;
    }
    p += "\n</script></body></html>";
    return p;
}

std::string landingPage(const char* hackerTag, const char* species, const char* setupPath) {
    std::string p = pageTop("PEDIA");
    labelled(p, "HACKERTAG", hackerTag);
    labelled(p, "CURRENT SPECIMEN", species ? species : "UNHATCHED EGG");
    if (setupPath) {
        p += "<p><a href='";
        p += setupPath;
        p += "'>SET UP HOME NETWORK</a></p>";
    }
    p += "<div class='hint'>The full 'Pedia runs from the habitat's SD card, and it isn't there."
         "</div></div></body></html>";
    return p;
}

}  // namespace mal
