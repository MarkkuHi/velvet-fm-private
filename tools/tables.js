// Numbers for the engine, the band and the hours of the places, taken from the web version so nothing is copied by hand
const fs=require('fs'),V='/home/claude/v/';const rd=f=>fs.readFileSync(V+f,'utf8');
const E=new Function(rd('engine.js')+rd('bank.js')+rd('groove.js')+';return{LUTL,VEL,EXPS,PRATE,PLEV,PMS,AMS,ALG,BANK,GROOVES}')();
const S=rd('scenes.js'),hex=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));
const HOUR=new Function(S.match(/const HOUR=\{[\s\S]*?\n[\s\S]*?\};/)[0]+';return HOUR')(),PLAN=new Function(S.match(/const PLAN=[\s\S]*?\]\]\];/)[0]+';return PLAN')(),NEON=S.match(/const NEON=(\[.*?\])/)[1].replace(/'/g,'"');
const H=rd('index.html'),FX0=eval(H.match(/const FX0=(\[.*?\]);/)[1]),base=eval('('+H.match(/const base=(\{.*?\})/)[1]+')'),VOL=eval(H.match(/const VOL=(\[.*?\])/)[1]);
let o='/* Made by tools/tables.js from the web version of Velvet FM. */\n';
const A=(t,n,v)=>{const f=v.flat(9);if(f.some(x=>!Number.isInteger(x)))throw n;o+=`static const ${t} ${n}[${f.length}] = {\n`;for(let i=0;i<f.length;i+=24)o+=f.slice(i,i+24).join(',')+',\n';o+='};\n'};
const R=Math.round,seq=(n,f)=>Array.from({length:n},(_,i)=>R(f(i)));
A('int16_t','SINE_T',seq(1025,i=>32767*Math.sin(i*Math.PI/512)));A('uint32_t','EXP_T',seq(257,i=>Math.min(65535.9*32768,2**(i/256)*2**30)));
A('uint16_t','TANH_T',seq(514,i=>32767*Math.tanh(i/128)));A('uint32_t','CUT_T',seq(130,i=>1048576*Math.tan(Math.PI*Math.min(.45,60*2**(i/128*8.2)/44100))));
A('uint8_t','LUTL',E.LUTL);A('uint8_t','VEL_T',E.VEL);A('uint8_t','EXPS',E.EXPS);A('uint8_t','PRATE',E.PRATE);A('int8_t','PLEV',E.PLEV);A('uint8_t','PMS_T',E.PMS);A('uint16_t','AMS_T',E.AMS.map(x=>R(x*65536/1.0001)));A('uint8_t','ALG_T',E.ALG);
o+=`static const uint8_t BANK[16][156] = {\n${E.BANK.map(b=>'{'+b.join(',')+'}').join(',\n')}};\n`;
const K=['cut','res','dist','cho','del','time','rev','size'];o+=`static const uint8_t FX0[16][8] = {${FX0.map(f=>'{'+K.map(k=>R(({...base,...f})[k]*100)).join(',')+'}').join(',')}};\n`;A('uint8_t','VOL_T',VOL.map(v=>R(v*64)));
o+='typedef struct { const char *name; uint8_t bpm, key, swing, dust, tape, space, major; int8_t patch[8]; uint8_t level[8]; const char *steps[8]; } style_t;\nstatic const style_t STYLES[8] = {\n';
for(const g of E.GROOVES)o+=`{"${g.n.toUpperCase()}",${g.bpm},${g.key},${R(g.sw*100)},${R(g.dust*100)},${R(g.tape*100)},${R(g.space*100)},${+g.ch[0].includes(4)},{${g.p}},{${g.l.map(x=>R(x*100))}},{${g.s.map(x=>`"${x}"`)}}},\n`;o+='};\n';
const HN=Object.keys(HOUR);o+='typedef struct { uint8_t sky[4][3]; uint16_t m[3], w, l, n; } hour_t;\nstatic const hour_t HOURS[] = {\n';for(const k of HN){const h=HOUR[k];o+=`{{${h.s.map(c=>'{'+hex(c)+'}')}},{${h.m.map(x=>R(x*256))}},${R(h.w*256)},${R(h.l*256)},${R(h.n*256)}},\n`}o+='};\n';
const PL=[0,1,4,7,9,11,13,15],WX={rain:1,fog:2};o+=`static const uint8_t PLAN[8][3][3] = {${PL.map(k=>'{'+PLAN[k].map(p=>`{${HN.indexOf(p[0])},${HN.indexOf(p[1])},${WX[p[2]]||0}}`)+'}')}};\n`;
A('uint8_t','NEON',JSON.parse(NEON).map(hex));fs.writeFileSync('/home/claude/fw/velvet-fm/src/tables.h',o);console.log(o.length);
