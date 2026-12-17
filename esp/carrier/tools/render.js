const fs=require('fs'),path=require('path'),pcbStackup=require('pcb-stackup');
const dir=process.argv[2], out=process.argv[3];
const files=fs.readdirSync(dir).filter(f=>!f.endsWith('.gbrjob'));
const layers=files.map(f=>({filename:f,gerber:fs.createReadStream(path.join(dir,f))}));
pcbStackup(layers,{color:{sm:'rgba(28,48,110,0.85)',ss:'#ffffff',cf:'#c9a35a',cu:'#d8b26a',fr4:'#4d542d',sp:'#999999',out:'#000'}}).then(s=>{
 fs.writeFileSync(out+'-top.svg',s.top.svg); fs.writeFileSync(out+'-bottom.svg',s.bottom.svg); console.log('ok');
}).catch(e=>{console.error(e);process.exit(1)});
