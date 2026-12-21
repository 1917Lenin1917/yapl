#!/usr/bin/env python3
"""Visualize YAPL disassembly from JSON.
Usage: python3 yapl_viz.py file.json [output.html]
       yapl --disassemble --json main.yapl | python3 yapl_viz.py -
"""

import html
import json
from pathlib import Path
import sys
import webbrowser


def flatten(root):
    objects = []

    def visit(co, parent=None):
        index = len(objects)
        children, constants = [], []
        objects.append({**co, "id": index, "parent": parent,
                        "children": children, "constants": constants})
        for i, constant in enumerate(co["constants"]):
            kind, value = constant["type"], constant["value"]
            child = None
            if kind == "code_object":
                child = visit(value, index)
                children.append(child)
                display = f'<code "{value["name"]}">'
            else:
                display = json.dumps(value, ensure_ascii=False) if kind == "string" else str(value)
            constants.append({"index": i, "type": kind, "display": display, "co_id": child})
        return index

    visit(root)
    return objects


def generate_html(filename, root):
    data_json = json.dumps(flatten(root)).replace("<", r"\u003c")
    basename = html.escape(Path(filename).name)

    header, script = TEMPLATE.split("@DATA@")
    return header.replace("@FILE@", basename) + data_json + script


TEMPLATE = r"""<!DOCTYPE html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>YAPL · @FILE@</title>
<style>
*{box-sizing:border-box}
:root{color-scheme:dark;--base:#101215;--panel:#16191d;--raised:#1e2228;--line:#2b3037;--fg:#e7ebef;--muted:#99a3b2;--dim:#818c9c;--accent:#60e4be;--wash:#18352f;--violet:#c1a8ff;--blue:#8ebeff;--gold:#f3be7b;--dot:#2c323b;--mono:'SFMono-Regular',Consolas,'Liberation Mono',monospace}
.light{color-scheme:light;--base:#fff;--panel:#f6f7f9;--raised:#e8ebef;--line:#dce1e6;--fg:#1b222a;--muted:#53606f;--dim:#647181;--accent:#007859;--wash:#dcf4eb;--violet:#6b43b9;--blue:#1c5db4;--gold:#964c08;--dot:#d5dce2}
body{margin:0;background:var(--base);color:var(--fg);font:14px system-ui,sans-serif;height:100dvh;display:flex;flex-direction:column}
header,footer,.bar,.flex,button,.tools,.search,.crumbs,summary{display:flex;align-items:center;gap:10px}
header,footer{background:var(--panel);padding:0 20px;flex-shrink:0}
header{height:60px;border-bottom:1px solid var(--line);gap:14px}
header strong{letter-spacing:1.6px;font-size:17px}
header span{color:var(--muted);font-size:14px}
.logo{width:29px;height:29px;color:var(--accent)}
.sep{width:1px;height:19px;background:var(--line)}
.grow{flex:1}
.file{font:13px var(--mono);overflow:hidden;white-space:nowrap;text-overflow:ellipsis}
button,input{background:none;color:inherit;font:inherit;border:0}
button{padding:6px;cursor:pointer;justify-content:center;border-radius:6px;color:var(--muted)}
button:hover{color:var(--fg);background:var(--raised)}
:focus-visible{outline:2px solid var(--accent);outline-offset:-2px}
svg{display:block;flex-shrink:0}
.icon{width:17px;height:17px;stroke:currentColor;fill:none;stroke-width:1.65;stroke-linecap:round;stroke-linejoin:round}
main{display:grid;grid-template-columns:var(--graph-width,clamp(250px,22vw,375px)) minmax(0,1fr) clamp(270px,23vw,410px);min-height:0;flex:1}
section,aside{min-width:0;min-height:0;display:flex;flex-direction:column}
aside{background:var(--panel)}
#left{position:relative;border-right:1px solid var(--line)}
#resize{position:absolute;right:-4px;top:0;bottom:0;width:8px;cursor:col-resize;z-index:2;touch-action:none}
#resize:hover,#resize:active{background:linear-gradient(90deg,transparent 3px,var(--accent) 3px 5px,transparent 5px)}
#right{border-left:1px solid var(--line)}
.bar{min-height:53px;padding:0 18px;font-size:13px;font-weight:600;border-bottom:1px solid var(--line)}
.bar .icon,summary .icon{color:var(--muted)}
.badge,kbd{font:11px var(--mono);padding:2px 6px;border-radius:5px;color:var(--muted);background:var(--raised)}
kbd{border:1px solid var(--line);display:inline-block}
#canvas{position:relative;overflow:hidden;flex:1;cursor:grab;touch-action:none;background:radial-gradient(var(--dot) 1px, transparent 1px) center/18px 18px,var(--base)}
#canvas:active{cursor:grabbing}
#graph{position:absolute;transform-origin:0 0;user-select:none}
#edges{position:absolute;overflow:visible;pointer-events:none}
.node{position:absolute;width:196px;height:84px;display:block;text-align:left;background:var(--panel);border:1px solid var(--line);border-radius:10px;padding:12px 14px;box-shadow:0 4px 14px #0001;color:var(--fg)}
.node.active{background:var(--wash);border-color:var(--accent);box-shadow:0 0 0 3px color-mix(in srgb,var(--accent) 10%,transparent)}
.node .flex{gap:9px;font:600 15px var(--mono)}
.node b{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.glyph{display:grid;place-items:center;width:26px;height:26px;border-radius:6px;background:var(--raised);color:var(--violet);font:italic 600 14px var(--mono);flex-shrink:0}
.active .glyph{background:var(--accent);color:var(--base)}
.node small{display:block;font:12px var(--mono);margin-top:11px;color:var(--muted)}
.port{position:absolute;left:calc(50% - 4px);width:8px;height:8px;border:2px solid var(--panel);background:var(--dim);border-radius:100%}
.active .port{background:var(--accent)}
.tools{position:absolute;bottom:20px;left:50%;transform:translateX(-50%);border:1px solid var(--line);border-radius:9px;gap:3px;padding:4px;background:var(--panel);box-shadow:0 4px 15px #0002}
#scale{font:12px var(--mono);width:48px}
.crumbs{overflow:auto;white-space:nowrap;gap:5px;font:14px var(--mono)}
.crumbs b{color:var(--accent)}
.crumbs button{padding:4px}
.search{width:clamp(140px,14vw,245px);background:var(--panel);border:1px solid var(--line);padding:6px 9px;border-radius:7px;gap:6px;color:var(--muted);font:12px system-ui;flex-shrink:0}
.search:focus-within{border-color:var(--accent)}
input{min-width:0;width:100%;outline:none!important;color:var(--fg)}
input::placeholder{color:var(--dim)}
.scroll{overflow:auto;flex:1;scrollbar-color:var(--line) transparent;scrollbar-width:thin}
table{width:100%;border-collapse:collapse;white-space:nowrap;text-align:left;font:13px var(--mono);font-variant-numeric:tabular-nums}
th{position:sticky;top:0;background:var(--panel);font:600 10px system-ui;letter-spacing:1.4px;text-transform:uppercase;color:var(--muted);height:36px;z-index:1}
td,th{padding:0 12px}
td{height:35px}
td:first-child,th:first-child{padding-left:23px;width:94px;color:var(--dim)}
td:nth-child(2){width:clamp(155px,13vw,230px);font-weight:bold}
tbody tr{cursor:pointer}
tbody tr:hover,.entry:hover{background:var(--raised)}
tbody tr.active{background:var(--wash);box-shadow:inset 3px 0 var(--accent)}
.active td:first-child,.accent,.link{color:var(--accent)}
.blue{color:var(--blue)}.purple{color:var(--violet)}.gold{color:var(--gold)}
.dim{color:var(--dim)}.muted{color:var(--muted)}
.link{display:inline-flex;font:inherit;padding:2px 5px;gap:4px}
.link:hover{text-decoration:underline}
#detail{border-top:1px solid var(--line);background:var(--panel);padding:14px 21px;font:13px/1.7 var(--mono);overflow:auto;max-height:24vh;overflow-wrap:anywhere}
#detail .flex{flex-wrap:wrap}
#detail small{letter-spacing:1.2px;font:600 10px system-ui;color:var(--muted);text-transform:uppercase}
#detail p{margin:5px 0 0;color:var(--muted);font:13px/1.6 system-ui}
details{border-bottom:1px solid var(--line);padding:0 0 10px}
details:not([open]){padding:0}
summary{cursor:pointer;list-style:none;padding:15px 17px;font-size:13px;font-weight:600}
summary::-webkit-details-marker{display:none}
summary svg{transform:rotate(-90deg);transition:transform .15s}
details[open] summary svg{transform:none}
.entry{display:grid;grid-template-columns:30px 1fr auto;width:100%;text-align:left;gap:8px;font:12px/1.5 var(--mono);padding:7px 18px;border-radius:0;color:var(--fg);overflow-wrap:anywhere}
.entry.active{background:var(--wash);color:var(--accent)}
.entry .type{color:var(--muted);font-size:11px}
.entry.active .type{color:var(--accent)}
.empty{padding:22px;color:var(--muted);font-size:13px}
footer{height:32px;border-top:1px solid var(--line);font:11px var(--mono);color:var(--muted)}
footer i{width:6px;height:6px;background:var(--accent);border-radius:50%}
nav{display:none}
@media(max-width:980px){
  #resize{display:none}
  nav{display:flex;justify-content:space-around;border-bottom:1px solid var(--line);padding:5px;font-size:13px}
  nav .active{color:var(--accent);background:var(--wash)}
  main{display:flex}main>*{flex:1}main>:not(.visible){display:none}
  .bar{padding:0 10px;gap:5px}header{height:50px;padding:0 13px;gap:9px}
  header span,header .sep,footer .hint,.search kbd{display:none}
  td,th{padding:0 6px}td:first-child,th:first-child{padding-left:12px;width:65px}
  td:nth-child(2){width:130px}table{font-size:12px}#detail{padding:10px 12px}
  footer{padding:0 10px}.search{width:125px}
}
</style>
<body>
<header>
<svg class="logo" viewBox="0 0 32 32" fill="currentColor"><path d="M1 3h8l7 11 7-11h8L19.5 21v8h-7v-8z"/><path opacity=".5" d="M1 15l8 12H1zM31 15v12h-8z"/></svg>
<strong>YAPL</strong><div class="sep"></div><span>Bytecode explorer</span><div class="grow"></div>
<div class="file">@FILE@</div><div class="sep"></div><button id="theme" title="Toggle color theme" aria-label="Toggle color theme"></button>
</header>
<nav><button data-tab="left">Graph</button><button data-tab="center" class="active">Bytecode</button><button data-tab="right">Inspector</button></nav>
<main>
<aside id="left"><div class="bar"><span data-icon="tree"></span>Object graph <span id="objects" class="badge"></span></div>
<div id="canvas"><div id="graph"></div>
<div class="tools">
<button id="minus" title="Zoom out" aria-label="Zoom out">−</button>
<button id="scale" title="Reset zoom"></button>
<button id="plus" title="Zoom in" aria-label="Zoom in">+</button>
<div class="sep"></div><button id="fit" data-icon="fit" title="Fit graph" aria-label="Fit graph"></button>
</div></div><div id="resize"></div></aside>
<section id="center" class="visible">
<div class="bar"><span data-icon="code"></span><div class="crumbs" id="path"></div><div class="grow"></div>
<label class="search"><span data-icon="search"></span><input id="query" type="search" placeholder="Search" aria-label="Find instruction"><kbd>/</kbd></label>
<button id="copy" data-icon="copy" title="Copy visible instructions" aria-label="Copy visible instructions"></button></div>
<div class="scroll" id="listing"><table><thead><tr><th>Offset</th><th>Opcode</th><th>Operands</th></tr></thead><tbody id="rows"></tbody></table>
<div id="empty" class="empty" hidden>No matching instructions</div></div>
<div id="detail"></div>
</section>
<aside id="right"><div class="bar"><span data-icon="inspect"></span>Inspector</div><div id="inspect" class="scroll"></div></aside>
</main>
<footer><i></i><span id="status"></span><div class="grow"></div><span class="hint">↑ ↓ Navigate · / Search · Esc Clear</span><span id="position"></span></footer>
<script>
const objects = @DATA@;
const $ = id => document.getElementById(id);
const esc = s => String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const paths = {
 tree:'M8 3h8v6H8zM3 16h6v5H3zM15 16h6v5h-6zM12 9v4M6 16v-3h12v3',
 code:'M7 7l-5 5 5 5M17 7l5 5-5 5M14 4l-4 16',
 search:'M18 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0M16 16l5 5',
 inspect:'M3 4h18v16H3zM14 4v16M6 9h5M6 13h3',
 copy:'M8 8h12v13H8zM4 16V3h12',
 check:'M4 12l5 5L20 6',
 down:'M6 9l6 6 6-6',
 fit:'M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5',
 sun:'M17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0M12 2v2M12 20v2M2 12h2M20 12h2M5 5l1 1M18 18l1 1M5 19l1-1M18 6l1-1',
 moon:'M20 15A9 9 0 0 1 9 4a9 9 0 1 0 11 11Z',
 cube:'M12 2l9 5v10l-9 5-9-5V7zM3 7l9 5 9-5M12 12v10'
};
const icon = key => `<svg class="icon" viewBox="0 0 24 24" aria-hidden="true"><path d="${paths[key]}"/></svg>`;
document.querySelectorAll('[data-icon]').forEach(el => el.innerHTML=icon(el.dataset.icon));
$('theme').innerHTML=icon('sun');
$('theme').onclick=()=> $('theme').innerHTML=icon(document.body.classList.toggle('light')?'moon':'sun');
function tab(id){
  document.querySelectorAll('main>*').forEach(el=>el.classList.toggle('visible',el.id===id));
  document.querySelectorAll('nav button').forEach(el=>el.classList.toggle('active',el.dataset.tab===id));
}
document.querySelector('nav').onclick=e=>{if(e.target.dataset.tab) tab(e.target.dataset.tab)};

// Each subtree occupies a contiguous horizontal strip.
const canvas=$('canvas'), graph=$('graph');
const widths=[], positions=[];
for(const obj of [...objects].reverse())
  widths[obj.id]=Math.max(1,obj.children.reduce((sum,id)=>sum+widths[id],0));
function layout(id,left,depth){
  positions[id]={x:(left+widths[id]/2)*222,y:depth*161};
  for(const child of objects[id].children){
    layout(child,left,depth+1);
    left+=widths[child];
  }
}
layout(0,0,0);
const width=widths[0]*222, height=Math.max(...positions.map(p=>p.y))+84;
const edges=objects.slice(1).map(obj=>{
  const p=positions[obj.parent], c=positions[obj.id], mid=c.y-39;
  return `<path d="M${p.x} ${p.y+84} C${p.x} ${mid+12} ${c.x} ${mid-12} ${c.x} ${c.y}" fill="none" stroke="var(--dim)" stroke-width="1.5"/>`;
}).join('');
graph.innerHTML=`<svg id="edges" width="${width}" height="${height}">${edges}</svg>`+objects.map(obj=>{
  const {x,y}=positions[obj.id];
  return `<button class="node" data-open="${obj.id}" style="left:${x-98}px;top:${y}px" title="${esc(obj.name)}">
    ${obj.parent!==null?'<i class="port" style="top:-5px"></i>':''}
    <span class="flex"><span class="glyph">${obj.isModule?icon('cube'):'ƒ'}</span><b>${esc(obj.name)}</b></span>
    <small>${obj.isModule?'module':obj.params.length+' params'} · ${obj.opcodes.length} ops</small>
    ${obj.children.length?'<i class="port" style="bottom:-5px"></i>':''}</button>`;
}).join('');
$('objects').textContent=objects.length;
let x=0,y=0,z=1,drag,dragged=false;
function transform(){
  graph.style.transform=`translate(${x}px,${y}px) scale(${z})`;
  $('scale').textContent=Math.round(z*100)+'%';
}
function fit(){
  if(!canvas.clientWidth)return;
  z=Math.max(.05,Math.min(1,(canvas.clientWidth-16)/width,(canvas.clientHeight-92)/height));
  x=(canvas.clientWidth-width*z)/2;y=(canvas.clientHeight-60-height*z)/2;
  transform();
}
function zoom(factor,px=canvas.clientWidth/2,py=canvas.clientHeight/2){
  const next=Math.max(.05,Math.min(3,z*factor));
  x=px-(px-x)*next/z;y=py-(py-y)*next/z;z=next;
  transform();
}
$('fit').onclick=fit;$('minus').onclick=()=>zoom(.8);$('plus').onclick=()=>zoom(1.25);
$('scale').onclick=()=>zoom(1/z);
new ResizeObserver(fit).observe(canvas);
$('resize').onpointerdown=e=>{
  e.preventDefault();
  $('resize').setPointerCapture(e.pointerId);
};
$('resize').onpointermove=e=>{
  if($('resize').hasPointerCapture(e.pointerId))
    document.body.style.setProperty('--graph-width',Math.max(230,Math.min(innerWidth*.45,e.clientX))+'px');
};
canvas.onwheel=e=>{
  e.preventDefault();
  const box=canvas.getBoundingClientRect();
  zoom(e.deltaY<0?1.12:1/1.12,e.clientX-box.left,e.clientY-box.top);
};
canvas.onpointerdown=e=>{
  dragged=false;
  if(e.target.closest('.tools')||e.button!==0)return;
  drag={x:e.clientX,y:e.clientY,ox:x,oy:y};
};
window.addEventListener('pointermove',e=>{
  if(!drag)return;
  const dx=e.clientX-drag.x,dy=e.clientY-drag.y;
  if(Math.abs(dx)+Math.abs(dy)>4)dragged=true;
  if(dragged){x=drag.ox+dx;y=drag.oy+dy;transform()}
});
window.onpointerup=window.onpointercancel=()=>drag=null;

let co,selected,lines,visible,searchText,incoming;
const pad=n=>String(n).padStart(5,'0');
function color(op){
  if(op.includes('CALL')||op.startsWith('MAKE'))return 'purple';
  if(op.startsWith('JMP')||['RETURN','HALT','FOR_ITER'].includes(op))return 'gold';
  if(op.startsWith('LOAD'))return 'blue';
  return 'accent';
}
function operand(instr,op){
  const {kind,value:v,name}=op;
  const prefix=name?`<span class="muted">${esc(name)}=</span>`:'';
  if(kind==='jump'){
    const target=instr.index+1+instr.operands.length+v;
    return `<span class="gold">${v>=0?'+':''}${esc(v)}</span> <button class="link" data-jump="${Number(target)}">→ ${esc(pad(target))}</button>`;
  }
  const global=instr.opcode.endsWith('_GLOBAL');
  const constant=kind==='const'?co.constants[v]:null;
  const ref=constant?.display??(kind==='name'?co.names[v]:kind==='local'?(global?objects[0]:co).locals[v]:undefined);
  if(ref===undefined)return prefix+'<span class="gold">'+esc(v)+'</span>';
  const content=constant?.co_id!=null
    ?`<button class="link" data-open="${constant.co_id}">${esc(ref)} ↗</button>`
    :`<span class="${constant?.type==='string'?'accent':constant?'gold':''}">${esc(ref)}</span>`;
  return prefix+`<span class="muted">${global?'global':kind}[${esc(v)}]</span> ${content}`;
}
function group(title,kind,entries){
  if(!entries.length)return '';
  return `<details open><summary>${icon('down')}${title}<span class="badge">${entries.length}</span></summary>`+
    entries.map(([text,type,child],i)=>`<button class="entry" data-ref="${kind}-${i}" ${child!=null?'data-open="'+child+'"':''}>
      <span class="dim">${String(i).padStart(2,'0')}</span><span class="${child!=null?'purple':type==='string'?'accent':''}">${esc(text)}</span>
      <span class="type">${esc(type)}${child!=null?' ↗':''}</span></button>`).join('')+'</details>';
}
function openObject(id){
  co=objects[id];
  tab('center');
  document.querySelectorAll('.node').forEach(n=>n.classList.toggle('active',+n.dataset.open===id));
  const crumbs=[];
  for(let o=co;o;o=objects[o.parent])
    crumbs.unshift(o===co?`<b>${esc(o.name)}</b>`:`<button data-open="${o.id}">${esc(o.name)}</button>`);
  $('path').innerHTML=crumbs.join('<span class="dim">/</span>');
  $('path').scrollLeft=$('path').scrollWidth;
  $('inspect').innerHTML=group('Parameters','param',co.params.map(p=>[p.name+(p.hasDefault?' = '+co.constants[p.constIndex]?.display:''),p.kind+' · #'+p.localIndex]))+
    group('Constants','const',co.constants.map(c=>[c.display,c.type,c.co_id]))+
    group('Locals','local',co.locals.map(n=>[n,'']))+
    group('Names','name',co.names.map(n=>[n,'']))+
    group('Exports','export',co.exports.map(e=>[e.name,e.kind+' · #'+e.index])) || '<div class="empty">No symbols</div>';
  $('inspect').scrollTop=0;
  incoming=new Map();
  searchText=[];
  const text=document.createElement('span');
  lines=co.opcodes.map((instr,i)=>{
    const jump=instr.operands.find(op=>op.kind==='jump');
    if(jump){
      const target=instr.index+1+instr.operands.length+jump.value;
      if(!incoming.has(target))incoming.set(target,[]);
      incoming.get(target).push(instr.index);
    }
    const args=instr.operands.map(o=>operand(instr,o)).join('<span class="dim">, </span>');
    text.innerHTML=args;
    searchText.push([pad(instr.index),instr.opcode,text.textContent].join(' ').toLowerCase());
    return `<tr data-row="${i}"><td>${esc(pad(instr.index))}</td><td class="${color(instr.opcode)}">${esc(instr.opcode)}</td><td>${args}</td></tr>`;
  });
  $('query').value='';
  filter();
}
function refs(instr){
  return instr.operands.map(op=>op.kind==='local'&&instr.opcode.endsWith('_GLOBAL')?'global-'+op.value:op.kind+'-'+op.value);
}
function filter(){
  const q=$('query').value.trim().toLowerCase();
  visible=co.opcodes.map((_,i)=>i);
  if(q)visible=visible.filter(i=>searchText[i].includes(q));
  $('rows').innerHTML=visible.map(i=>lines[i]).join('');
  $('empty').hidden=!!visible.length;
  $('listing').scrollTop=0;
  $('status').textContent=(q?visible.length+' / ':'')+co.opcodes.length+' instructions · '+co.constants.length+' constants';
  select(visible[0]);
}
function select(i,scroll=false){
  selected=i;
  $('rows').querySelector('.active')?.classList.remove('active');
  const instr=co.opcodes[i];
  const keys=instr?refs(instr):[];
  document.querySelectorAll('.entry').forEach(el=>el.classList.toggle('active',keys.includes(el.dataset.ref)));
  $('detail').hidden=!instr;
  $('position').textContent=instr?'IP '+pad(instr.index):'';
  if(!instr)return;
  const row=$('rows').querySelector('[data-row="'+i+'"]');
  row.classList.add('active');
  if(scroll)row.scrollIntoView({block:'center'});
  const sources=incoming.get(instr.index)??[];
  const count=instr.operands.length+1;
  const args=instr.operands.map(o=>operand(instr,o)).join(', ');
  $('detail').innerHTML=`<div class="flex"><small>Selected</small><span class="${color(instr.opcode)}">${esc(instr.opcode)}</span>
    <span class="grow"></span><span class="dim">${count} word${count===1?'':'s'}</span></div>
    <div><span class="dim">${pad(instr.index)} · </span>${args||'No operands'}</div>`+
    (sources.length?'From '+sources.map(offset=>`<button class="link" data-jump="${Number(offset)}">${esc(pad(offset))}</button>`).join(''):'');
}
function jump(i){
  if(i===-1)return;
  if(!visible.includes(i)){$('query').value='';filter()}
  tab('center');select(i,true);
}
document.addEventListener('click',e=>{
  const el=e.target.closest('[data-open],[data-row],[data-jump],[data-ref]');
  if(!el)return;
  const d=el.dataset;
  if(d.open!==undefined){
    if(!(dragged&&e.detail&&graph.contains(el)))openObject(+d.open);
  }else if(d.jump!==undefined)jump(co.opcodes.findIndex(o=>o.index===+d.jump));
  else if(d.row!==undefined)select(+d.row);
  else{
    const [kind,i]=d.ref.split('-');
    const key=kind==='param'?'local-'+co.params[i].localIndex:kind==='export'?co.exports[i].kind.toLowerCase()+'-'+co.exports[i].index:d.ref;
    const matches=co.opcodes.flatMap((o,i)=>refs(o).includes(key)?[i]:[]);
    if(matches.length)jump(matches.find(i=>i>selected)??matches[0]);
    else $('position').textContent='No references';
  }
});
$('query').oninput=filter;
window.onkeydown=e=>{
  if(e.metaKey||e.ctrlKey||e.altKey)return;
  if(e.key==='Escape'){$('query').value='';$('query').blur();filter();return}
  if(e.target.tagName==='INPUT')return;
  if(e.key==='/'){e.preventDefault();tab('center');$('query').focus()}
  if(e.key==='ArrowDown'||e.key==='ArrowUp'){
    e.preventDefault();
    const i=visible[visible.indexOf(selected)+(e.key==='ArrowDown'?1:-1)];
    if(i!==undefined)select(i,true);
  }
};
$('copy').onclick=async()=>{
  try{
    await navigator.clipboard.writeText([...$('rows').rows].map(r=>[...r.cells].map(c=>c.textContent).join('  ')).join('\n'));
    $('copy').innerHTML=icon('check');
    setTimeout(()=>$('copy').innerHTML=icon('copy'),1300);
  }catch{$('position').textContent='Clipboard unavailable'}
};
openObject(0);
</script>
</body></html>"""


def main():
    if len(sys.argv) > 3 or (len(sys.argv) == 1 and sys.stdin.isatty()):
        sys.exit(__doc__)

    source = sys.argv[1] if len(sys.argv) > 1 else "-"
    try:
        if source == "-":
            root = json.load(sys.stdin)
            filename = root["name"]
            output = Path("yapl.html")
        else:
            filename = Path(source)
            root = json.loads(filename.read_text(encoding="utf-8"))
            output = filename.with_suffix(".html")
        if len(sys.argv) == 3:
            output = Path(sys.argv[2])
        if source != "-" and output.resolve() == filename.resolve():
            sys.exit("Output would overwrite the JSON input")
        output.write_text(generate_html(filename, root), encoding="utf-8")
    except (OSError, ValueError, KeyError, TypeError) as error:
        sys.exit(f"yapl-viz: {error}")

    print(f"  written  {output}")
    webbrowser.open(output.resolve().as_uri())


if __name__ == "__main__":
    main()
