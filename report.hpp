#pragma once

// Local result viewer. All geometry comes from the scene reloaded for verification.
// The three wavelength channels at each station share a single physical aperture.
namespace prism_report {
vector<V> footprint(const Optic& part){
    // Orthographic silhouette of a convex extrusion, including tilted end faces.
    vector<V> p=Hull(part).points;
    sort(p.begin(),p.end(),[](V a,V b){return a.x==b.x?a.y<b.y:a.x<b.x;});
    vector<V> poly;
    for(int pass=0;pass<2;pass++){
        const size_t base=poly.size();
        for(V q:p){
            while(poly.size()>base+1){
                V a=poly[poly.size()-2],b=poly.back();
                if(cross(b-a,q-a).z>1e-10)break;
                poly.pop_back();
            }
            poly.push_back(q);
        }
        poly.pop_back();
        reverse(p.begin(),p.end());
    }
    return poly;
}

void writeData(ostream& html,ostream& csv,const Scene& scene){
    auto vec=[](V v){
        ostringstream s;s<<setprecision(16)<<v.x<<','<<v.y<<','<<v.z;
        return s.str();
    };
    csv<<"station,element,material,x_mm,y_mm,z_mm,local_x_mm,local_y_mm,local_z_mm,"
           "yaw_deg,pitch_deg,roll_deg,reflectance,aperture_w_mm,aperture_h_mm,fan_deg,spread_deg,"
           "dir_x,dir_y,dir_z,wavelength_nm,power_W\n"<<setprecision(16);
    const bool grouped=scene.lamps.size()==3*scene.parts.size();
    Grid sink(1,1);
    html<<"const optics=[\n"<<setprecision(16);
    for(size_t j=0;j<scene.parts.size();++j){
        const auto& p=scene.parts[j];
        const char* material=p.kind==Mirror?"Mirror":(p.mat==1?"N-BK7":"N-SF11");
        csv<<j+1<<','<<names[p.kind]<<','<<material<<','<<vec(p.center)<<','<<vec(p.size)<<','<<vec(p.angles)<<',';
        if(p.kind==Mirror)csv<<p.rho;
        csv<<",,,,,,,,,\n";
        html<<"{name:'"<<names[p.kind]<<"',mat:'"<<material<<"',p:["<<vec(p.center)<<"],size:["<<vec(p.size)
            <<"],angles:["<<vec(p.angles)<<"],rho:"<<p.rho<<",outline:[";
        for(V v:footprint(p))html<<'['<<v.x<<','<<v.y<<"],";
        html<<"],chief:[";
        if(grouped){
            auto first=scene.lamps.begin()+3*j;
            const Lamp& lamp=*max_element(first,first+3,[](const Lamp& a,const Lamp& b){return a.watts<b.watts;});
            // At most one branch can retain more than half the original ray power.
            // Use the center of the brightest channel for the interactive overlay.
            Engine trace{scene,sink,[&](V a,V b,V,double){
                html<<"[["<<vec(a)<<"],["<<vec(b)<<"]],";
            }};
            trace.cutoff=.5;
            trace.lamp(lamp,1,5,1,1);
        }
        html<<"]},\n";
    }
    html<<"];\nconst lamps=[\n";
    for(size_t j=0;j<scene.lamps.size();++j){
        const auto& l=scene.lamps[j];
        BeamFrame frame(l,scene.mode);
        size_t group=grouped?1+j/3:0;
        csv<<group<<",lamp,,"<<vec(l.p)<<",,,,"<<vec(l.angles)<<",,"<<l.width<<','<<l.height
           <<','<<l.fan<<','<<l.spread<<','<<vec(frame.d)<<','<<l.nm<<','<<l.watts<<'\n';
        html<<"{id:"<<group<<",p:["<<vec(l.p)<<"],angles:["<<vec(l.angles)<<"],d:["<<vec(frame.d)
            <<"],w:"<<l.width<<",h:"<<l.height<<",nm:"<<l.nm<<",power:"<<l.watts<<"},\n";
    }
    html<<"];\n";
}

constexpr char pageStart[]=R"doc(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>PrismLab · Inverse design</title>
<style>
:root{color-scheme:dark;--bg:#0d121a;--line:#2b3748;--panel:#141d2a;--text:#ecf2fa;--muted:#a7b7cc;--aqua:#71e4d0}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:15px/1.45 "Segoe UI",Arial,sans-serif;font-variant-numeric:tabular-nums}
main{max-width:1260px;margin:auto;padding:30px 4% 48px}
header,nav,.row,.tools,.channels,figcaption{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
header,.row,figcaption{justify-content:space-between}
header{padding-bottom:20px;border-bottom:1px solid var(--line)}
.logo{font-size:20px;font-weight:650;letter-spacing:-.6px}
.logo svg{vertical-align:middle;margin-right:9px}
.logo span{font-size:14px;font-weight:400;letter-spacing:.2px;color:var(--muted);margin-left:16px}
a{color:var(--aqua);text-underline-offset:4px;text-decoration-color:#327a77}
a:hover{color:#fff}
nav{font-size:14px;gap:20px}
h1,h2,h3,p,figure{margin:0}
h1{font-size:clamp(24px,3vw,34px);font-weight:600;letter-spacing:-.9px}
h2{font-size:22px;font-weight:600;letter-spacing:-.4px}
h3{font-size:17px;font-weight:600}
p,small,td:first-child{color:var(--muted)}
small{font-size:13px}
.intro{margin:22px 0 18px}
.intro p{margin-top:5px}
.gallery{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:14px}
figure{background:#000;border:1px solid var(--line);border-radius:10px;overflow:hidden;display:flex;flex-direction:column}
figure img{display:block;width:100%;height:100%;min-height:90px;max-height:400px;object-fit:contain;image-rendering:pixelated}
figure a{display:flex;align-items:center;flex:1}
figcaption{padding:11px 14px;background:var(--panel);font-weight:600}
figcaption small{font-weight:400}
.metrics{display:grid;grid-template-columns:repeat(4,1fr);margin:20px 0 10px;gap:10px}
.metric{border-left:2px solid #394e69;padding-left:14px}
.metric:first-child{border-color:var(--aqua)}
.metric:first-child strong{color:var(--aqua)}
strong{display:block;font-size:25px;font-weight:550;letter-spacing:-.6px}
section{border-top:1px solid var(--line);margin:26px 0 0;padding-top:22px}
section>p{margin:6px 0 14px}
button,select{font:inherit;color:var(--text);border:1px solid #425673;border-radius:6px;background:#1c2a3c;cursor:pointer;padding:5px 10px}
button:hover,select:hover{background:#2c4058}
button:disabled{cursor:default;opacity:.5}
button:focus-visible,select:focus-visible,a:focus-visible{outline:2px solid var(--aqua);outline-offset:2px}
.tools{font-size:14px;gap:7px}
.work{display:grid;grid-template-columns:minmax(0,1fr) minmax(305px,35%);border:1px solid var(--line);border-radius:12px;overflow:hidden}
.plan{background:#080e17;min-width:0;display:flex;flex-direction:column;justify-content:center}
#bench{display:block;width:100%;height:415px;user-select:none}
#bench *{vector-effect:non-scaling-stroke}
#bench .part{cursor:pointer;stroke:#77c6f3;fill:#194667;stroke-width:1}
#bench .part:hover{fill:#376b92;stroke:white}
#bench .selected{fill:#207465;stroke:var(--aqua);stroke-width:2}
#bench .lamp{fill:#ffbf69;stroke:#122339;stroke-width:.75;pointer-events:none}
#bench .lamp.off{fill:#596475}
#bench .grid{stroke:#1c2b3e}
#bench .axis{stroke:#456077;stroke-dasharray:4 4}
.key{display:flex;flex-wrap:wrap;justify-content:center;gap:14px;color:var(--muted);font-size:13px;padding:9px 12px}
.key span:before{content:"";width:9px;height:9px;display:inline-block;border-radius:2px;background:#77c6f3;margin-right:6px}
.key span:nth-child(2):before{background:#ffbf69;border-radius:50%}
.key span:nth-child(3):before{background:var(--aqua)}
#readout{background:var(--panel);padding:20px;min-width:0}
table{border-collapse:collapse;width:100%;font-size:14px}
td{padding:6px 0;border-bottom:1px solid var(--line)}
td:last-child{text-align:right;padding-left:6px}
#readout table{margin:10px 0 16px}
#readout td:first-child{min-width:88px}
#readout td:last-child{overflow-wrap:anywhere}
.channels{gap:7px;margin-top:10px}
.channels div{flex:1;text-align:center;background:#0e1622;padding:6px 4px;border-radius:5px;font-size:14px}
.channels small{display:block}
.channels div:nth-child(1) small{color:#ffa0a4}
.channels div:nth-child(2) small{color:#8ee5a8}
.channels div:nth-child(3) small{color:#88bdff}
details{margin-top:15px;font-size:14px;color:var(--muted)}
summary{cursor:pointer;color:var(--text);width:fit-content}
details p{margin-top:8px}
.flow{height:10px;display:flex;background:#354251;border-radius:5px;overflow:hidden;margin:15px 0}
.stats{display:flex;flex-wrap:wrap;gap:16px 34px;margin-bottom:12px}
.stats b{font-size:17px;font-weight:500;display:block}
.stats small{display:block}
@media(max-width:870px){.work{grid-template-columns:1fr}.metrics{grid-template-columns:1fr 1fr}.gallery{gap:7px}figcaption{gap:3px 10px}#bench{height:350px}}
@media(max-width:580px){.gallery{grid-template-columns:1fr}main{padding-top:16px}.logo span{margin-left:6px}#bench{height:275px}.key{gap:9px}#readout{padding:12px}.tools{gap:5px}strong{font-size:21px}figure img{max-height:260px}}
</style>
</head>
<body>
<main>
<header>
<div class="logo"><svg width="34" height="30" viewBox="0 0 34 30" aria-hidden="true">
<path d="M1 26 15 2 29 26Z" stroke="#d7efff" stroke-width="2" fill="#223c54"/>
<path d="M0 17H18" stroke="white" stroke-width="2"/>
<path d="M18 17L34 10" stroke="#ff818b" stroke-width="2"/>
<path d="M18 17H34" stroke="#7bf3b6" stroke-width="2"/>
<path d="M18 17L34 24" stroke="#80bfff" stroke-width="2"/>
</svg>PrismLab<span>Inverse design</span></div>
<nav><a href="layout.scene" download>Scene</a><a href="placements.csv" download>Placements CSV</a><a href="detector.csv" download>Detector CSV</a><a href="report.txt">Run log</a></nav>
</header>
<div class="intro">
<h1 id="title"></h1>
<p id="desc"></p>
</div>
)doc";
constexpr char pageBody[]=R"doc(
<div class="gallery">
<figure><figcaption>Target<small id="resolution"></small></figcaption><a href="target.png"><img src="target.png" alt="Resampled target"></a></figure>
<figure><figcaption>Prediction<small>Independent retrace</small></figcaption><a href="prediction.png"><img src="prediction.png" alt="Light on the detector"></a></figure>
<figure><figcaption>Absolute error<small>Linear RGB</small></figcaption><a href="error.png"><img src="error.png" alt="Absolute channel differences"></a></figure>
</div>
<div class="metrics" id="metrics"></div>
<small>Lower error means a closer fit. The score is the norm of the XYZ residual divided by the target XYZ norm across all pixels.</small>
<details id="baseline" hidden>
<summary>Compare the initial positions and tilts</summary>
<p>Each optic starts centered on its rail with zero extra tilt. The first comparison keeps the optimized source powers fixed. The second fits the powers again for the initial positions.</p>
<div class="gallery" style="margin-top:12px">
<figure><figcaption>Initial<small>Fixed powers</small></figcaption><a href="neutral.png"><img src="neutral.png" loading="lazy" alt="Initial layout with the optimized powers"></a></figure>
<figure><figcaption>Initial<small>Refitted powers</small></figcaption><a href="baseline.png"><img src="baseline.png" loading="lazy" alt="Initial layout with refitted powers"></a></figure>
<figure><figcaption>Optimized<small>Final powers</small></figcaption><a href="prediction.png"><img src="prediction.png" alt="Optimized layout"></a></figure>
</div>
<p><a href="neutral.scene" download>Initial scene with fixed powers</a> · <a href="baseline.scene" download>Initial scene with refitted powers</a> · <a href="rail.csv" download>Rail settings CSV</a></p>
</details>
<section>
<div class="row">
<h2>Placement plan</h2>
<div class="tools">
<label><input type="checkbox" id="rays" checked> Chief ray</label>
<button id="back" aria-label="Previous optic">←</button>
<select id="select" aria-label="Selected optic"></select>
<button id="next" aria-label="Next optic">→</button>
<button id="zoom">Isolate</button>
</div>
</div>
<p id="instruction"></p>
<div class="work">
<div class="plan">
<svg xmlns="http://www.w3.org/2000/svg" id="bench" role="group" aria-label="Plan view of the optical assembly"></svg>
<div class="key"><span>Optic</span><span>Active source</span><span>Selection</span><small id="grid"></small></div>
</div>
<div id="readout" aria-live="polite"></div>
</div>
<details><summary>Coordinates and assembly assumptions</summary>
<p>The detector lies at z = 0 with its origin at center. The plan shows +x right and +y down. Height above the detector is +z. The dashed lines cross at the origin. Blue shapes show the full projected silhouettes. Dots mark aperture centers. The arrow shows the projected launch direction and has no physical length.</p>
<p>The gold line traces the central ray of the selected source’s highest-power channel, following branches that retain over half the launch power. The ring marks where this ray reaches z = 0. The detector prediction includes the other channels, aperture samples and weaker branches.</p>
<p>All positions and dimensions use millimeters. Each optic rotates about the center of its local bounding box. The scene uses Rz(yaw) Ry(pitch) Rx(roll) in degrees. Local dimensions give the section width, section height and extrusion length. Each source combines collimated wavelength channels at one aperture. Powers are radiant output in milliwatts. The CSV stores watts with full precision.</p>
<p>Allow space for mounts, beam shaping and alignment. Ideal source planes have no housing. Surface quality, manufacturing tolerances and detector response can change the result.</p>
</details>
</section>
<section>
<div class="row"><h2>Power balance</h2><small id="closure"></small></div>
<div class="flow" id="flow"></div>
<div class="stats" id="stats"></div>
<small>Escaped rays miss the detector. The tracer reports remaining power at its depth and intensity limits as truncated.</small>
<details><summary>How to read the images and scores</summary>
<p>PrismLab interprets the input as sRGB over black, fits nonnegative source powers, reloads the saved layout and traces it again with denser aperture sampling. The score uses linear CIE XYZ values before display clipping. A black target with zero output has zero error by convention.</p>
<p>The target sets the brightness scale. A reference white pixel has Y = 1, equivalent to 683 lux in this simulation. The detector file gives pixel centers, irradiance in W/m², illuminance in lux and CIE XYZ integrals per square meter. The error image uses absolute linear RGB differences. All PNG previews clip to the display range and apply sRGB encoding.</p>
</details>
</section>
</main>
<script>
"use strict";
)doc";

constexpr char pageEnd[]=R"doc(
const $=id=>document.getElementById(id);
const fmt=(n,d=3)=>Number(n.toFixed(d)).toString();
const vec=(v,d=3)=>v.map(n=>fmt(n,d)).join(' · ');
const pct=n=>(100*n).toFixed(2)+'%';
const mw=n=>Number((n*1000).toPrecision(5))+' mW';
const [w,h]=size;
const rail=mode==='rail';
const labels={right:'Right-angle prism',mirror:'Plane mirror',hexagon:'Hexagonal prism',triangle:'Triangular prism',block:'Block'};
const active=lamps.filter(l=>l.power>0).length;
const sources=optics.map((p,i)=>lamps.filter(l=>l.id===i+1));
const title=rail?'Fixed-source rail layout':(mode==='strokes'?'Stroke layout':'Panel layout');
$('title').textContent=title;
$('resolution').textContent=res.join(' × ')+' px';
$('desc').textContent=!optics.length?'No optical components were placed.':
    rail?'Each rail has a fixed light source. The solver adjusts the position and tilt of a stock optic and tunes the channel powers.':
    'Each '+(mode==='strokes'?'oriented stroke':'rectangular region')+' uses a fitted optic and a dedicated source aperture. The dimensions are custom.';
if(rail)$('baseline').hidden=false;
$('metrics').innerHTML=[['Retraced XYZ error',pct(errors[1])],['Fitted XYZ error',pct(errors[0])],['Optics',optics.length],['Active channels',active]]
 .map(([k,v])=>'<div class="metric"><small>'+k+'</small><strong>'+v+'</strong></div>').join('');
$('instruction').textContent='Detector '+fmt(w)+' × '+fmt(h)+' mm. '+(optics.length?'Select an optic on the plan or from the list.':'');
const parts=$('select'),svg=$('bench');
let zoom=false;
const id=i=>'#'+String(i+1).padStart(2,'0');
optics.forEach((o,i)=>parts.add(new Option(id(i)+' · '+o.mat,i)));
if(!optics.length)document.querySelector('.tools').style.display='none';
function inspect(i){
    if(i<0){
        $('readout').innerHTML='<h3>Empty layout</h3><p>No optic to select.</p>';
        return;
    }
    const part=optics[i], group=sources[i], src=group[0];
    const row=(k,v)=>'<tr><td>'+k+'</td><td>'+v+'</td></tr>';
    const mirror=part.name==='mirror';
    $('readout').innerHTML='<h3>'+id(i)+' &nbsp; '+labels[part.name]+'</h3><table>'+
        (mirror?row('Reflectance',pct(part.rho)):row('Glass',part.mat))+
        row('X, Y, Z (mm)',vec(part.p))+row('Size (mm)',part.size.map(n=>fmt(n)).join(' × '))+
        row('Yaw, pitch, roll (°)',vec(part.angles))+'</table>'+
        (src?'<h3>Source aperture</h3><table>'+row('X, Y, Z (mm)',vec(src.p))+
        row('W × H (mm)',fmt(src.w)+' × '+fmt(src.h))+row('Yaw, pitch, roll (°)',vec(src.angles))+
        row('Direction',vec(src.d,5))+'</table><div class="channels">'+
        group.map(l=>'<div><small>'+l.nm+' nm</small>'+mw(l.power)+'</div>').join('')+'</div>':'');
}
function plan(i){
    const shown=zoom?[optics[i]]:optics;
    const points=shown.flatMap(o=>o.outline);
    const chief=i>=0&&$('rays').checked?optics[i].chief:[];
    if(zoom&&!rail)points.push(...chief.flat());
    if(!zoom)points.push([-w/2,-h/2],[w/2,h/2],...lamps.map(l=>l.p));
    const xs=points.map(p=>p[0]),ys=points.map(p=>p[1]);
    const a=Math.min(...xs),b=Math.max(...xs),c=Math.min(...ys),d=Math.max(...ys);
    const scale=Math.max(b-a,d-c,1),p=.06*scale;
    svg.setAttribute('viewBox',[a-p,c-p,b-a+2*p,d-c+2*p].join(' '));
    const tick=10**Math.floor(Math.log10(scale/5));
    const step=[1,2,5,10].map(n=>n*tick).find(n=>n>=scale/10);
    $('grid').textContent=fmt(step,5)+' mm grid';
    let body='<rect x="'+(-w/2)+'" y="'+(-h/2)+'" width="'+w+'" height="'+h+'" fill="#0e1928" stroke="#647993"/>';
    const line=(x,y,u,v)=>'<line x1="'+x+'" y1="'+y+'" x2="'+u+'" y2="'+v+'" class="'+(x===0&&u===0||y===0&&v===0?'axis':'grid')+'"/>';
    for(let k=Math.ceil(a/step);k<=b/step;k++)body+=line(k*step,c,k*step,d);
    for(let k=Math.ceil(c/step);k<=d/step;k++)body+=line(a,k*step,b,k*step);
    shown.forEach((o,n)=>{
        const j=zoom?i:n;
        body+='<polygon data-id="'+j+'" class="part '+(j===i?'selected':'')+'" points="'+o.outline.join(' ')+'"><title>'+id(j)+' · '+labels[o.name]+'</title></polygon>';
    });
    chief.forEach(([start,end])=>{
        body+='<line x1="'+start[0]+'" y1="'+start[1]+'" x2="'+end[0]+'" y2="'+end[1]+'" stroke="#ffbf69" stroke-width="1.5" pointer-events="none"/>';
        if(Math.abs(end[2])<1e-6)body+='<circle cx="'+end[0]+'" cy="'+end[1]+'" r="'+.009*scale+'" fill="none" stroke="#ffbf69" stroke-width="2" pointer-events="none"/>';
    });
    sources.forEach((group,j)=>{
        if(!group.length||zoom&&i!==j)return;
        const l=group[0],[x,y]=l.p,lit=group.some(s=>s.power>0);
        const r=scale*(j===i?.007:.004);
        if(i===j&&Math.hypot(l.d[0],l.d[1])>1e-8){
            body+='<path d="M0 0 H6 M4 -1.2 L6 0 L4 1.2" transform="translate('+x+' '+y+') rotate('+Math.atan2(l.d[1],l.d[0])*180/Math.PI+') scale('+r+')" fill="none" pointer-events="none" stroke="'+(lit?'#ffbf69':'#9baec4')+'" stroke-width="2"/>';
        }
        body+='<circle class="lamp '+(lit?'':'off')+'" cx="'+x+'" cy="'+y+'" r="'+r+'"/>';
    });
    svg.innerHTML=body;
}
function select(i){
    const n=optics.length;
    i=n?(i+n)%n:-1;
    parts.selectedIndex=i;
    plan(i);inspect(i);
}
svg.onclick=e=>{
    const hit=e.target.closest('[data-id]');
    if(hit)select(Number(hit.dataset.id));
};
parts.onchange=()=>select(parts.selectedIndex);
$('rays').onchange=()=>plan(parts.selectedIndex);
$('next').onclick=()=>select(parts.selectedIndex+1);
$('back').onclick=()=>select(parts.selectedIndex-1);
$('zoom').onclick=()=>{
    zoom=!zoom;
    $('zoom').textContent=zoom?'Show all':'Isolate';
    plan(parts.selectedIndex);
};
select(0);
const [input,detected,lost,escaped,cut,balance]=energy;
const power=[['Input',input,'#edf4fe'],['Detector',detected,'#71e4d0'],['Absorbed',lost,'#ffc477'],['Escaped',escaped,'#75acff'],['Truncated',cut,'#d1a2fc']];
$('flow').innerHTML=power.slice(1).map(([k,v,color])=>'<span title="'+k+'" style="background:'+color+';width:'+(input?100*v/input:0)+'%"></span>').join('');
$('stats').innerHTML=power.map(([k,v,color])=>'<div><small style="color:'+color+'">'+k+'</small><b>'+mw(v)+'</b></div>').join('');
$('closure').textContent='Balance residual '+balance.toExponential(2)+' W';
</script>
</body>
</html>
)doc";
} // namespace prism_report

void designReport(const Scene& s,Path out,int w,int h,const char* mode,double fitError,double retraceError,Energy energy){
    ofstream html(out/"report.html"),csv(out/"placements.csv");
    const string label=string(mode)=="rail"?"rail":string(mode)=="strokes"?"strokes":"panels";
    html<<prism_report::pageStart<<prism_report::pageBody;
    prism_report::writeData(html,csv,s);
    html<<"const mode='"<<label<<"',size=["<<s.width<<','<<s.height<<"],res=["<<w<<','<<h
        <<"],errors=["<<fitError<<','<<retraceError<<"],energy=["<<energy.input<<','<<energy.detected
        <<','<<energy.lost<<','<<energy.escaped<<','<<energy.cut<<','<<energy.error()<<"];\n"
        <<prism_report::pageEnd;
    html.close();csv.close();
    check(bool(html)&&bool(csv),"Cannot export design report or placement table");
}
