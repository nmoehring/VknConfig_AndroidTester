const E=require('../editor.js');
let bad=0; const start=(text='')=>({text,at:text.length,sel:null});
const show=e=>e.sel?e.text.slice(0,e.sel[0])+'{'+e.text.slice(...e.sel)+'}'+e.text.slice(e.sel[1]):e.text.slice(0,e.at)+'_'+e.text.slice(e.at);
const D=(f,v)=>'D'; 
function go(from,keys,log){let e=typeof from==='string'?start(from):from;const out=[];for(const k of keys.split(' ').filter(Boolean)){const r=({U:'up',D:'down',L:'left',R:'right'})[k]?E.move(e,({U:'up',D:'down',L:'left',R:'right'})[k]):k==='F'?E.flip(e,D):k==='<'?E.rub(e):E.type(e,{'^':'pow','*':'×','(':'par'}[k]??k);out.push(k+':'+(r?show(r)+' '+E.sign(r):'NO'));if(r)e=r;}if(log)console.log(from.text??from,'|',out.join('\n    '));return e;}
const t=(from,keys,want)=>{const g=show(go(from,keys));if(g!==want){bad++;console.log('BAD',JSON.stringify(from),keys,'\n  got ',g,'\n  want',want);go(from,keys,1)}};
t('','x ^ 2 R + 3','x^(2)+3_'); t('','x ^ 2 + 1 R R + 3','x^(2+1)+3_');
t('','3 F','-3_'); t('','3 F F','3_'); t('','x * 3 F','x*3^(-1)_'); t('','x * 3 F F','x*3_');
t('','x ^ 3 * 2 F','x^([3|2_])'); t('','x ^ 3 * 2 F F','x^(3*2_)'); t('','x ^ 3 * 2 F R R + 1','x^([3|2])+1_');
t('','x ^ 2 L','x^{(2)}'); 
t('x^(2)','U','x{^(2)}'.replace('{^','^{')); t('x^(2)','U F','x^{([1|2])}'); t('x^(2)','U F F','x^{(2)}');
t('x^(2)','U R + 1','x^(2)+1_'); t('x^(2)','U L','{x^(2)}');
t('x^(2^(3))','U U','x^(2^{(3)})'); t('x^(2^(3))','U U R','x^(2^(3)_)'); t('x^(2^(3))','U U L','x^{(2^(3))}');
t('x^([1|2])','U D','x^([{1}|2])'); t('x^([1|2])','U D R','x^([1|{2}])'); t('x^([1|2])','U D R L','x^([{1}|2])'); t('x^([1|2])','U D R R','x^{([1|2])}'); t('x^([1|2])','U D R R R','x^([1|2])_');
t('x^([1|2])','U D R 3','x^([1|3_])'); t('x^([1|2])','U D 5','x^([5_|2])'); t('x^([1|2])','U D 5 R 7','x^([5|7_])');
t('x^(2+z)','U D','x^({2}+z)'); t('x^(2+z)','U D R','x^(2+{z})'); t('x^(2+z)','U D R R','x^{(2+z)}');
t('x^(2z)','U D R R R','x^(2z)_'); t('x^(2)','U 5','x^(5_)'); t('x^(2)','U 5 R','x^(5)_');
t('','( x + 1 ( ^ 2','(x+1)^(2_)'); t('x+1','( ( ','x+1()_'.replace('()_','((_))'));
t('x^(2)','<','x^(2_)'); t('x^(2)','< < <','x_'); t('','x ^ R','x_'); t('','x ^ F 2','x^(-2_)'); t('','x ^ 2 F','x^([1|2]_)'.replace('[1|2]_','[1|2_]'));
t('x+z^(2)','L','x+{z^(2)}'); t('x+z^(2)','L L','{x}+z^(2)'); t('x+z^(2)','L L L','{x+z^(2)}'); t('x+z^(2)','L L L R','x+z^(2)_'); t('x+z^(2)','L U','x+z^{(2)}'); t('x+z^(2)','L L F','{-x}+z^(2)'); t('x+z^(2)','L L F F','{x}+z^(2)');
// random walks: always balanced, never stuck, double flips restore
const bal=s=>{const st=[];for(const c of s){if('(['.includes(c))st.push(c);else if(c===')'&&st.pop()!=='(')return 0;else if(c===']'&&st.pop()!=='[')return 0}return !st.length};
const keys='U D L R U D L R F < 1 2 3 x z + * ^ ('.split(' '); let seed=5;const rnd=n=>(seed=(seed*1103515245+12345)&0x7fffffff,(seed>>8)%n);
let flips=0,same=0,shown=0;
for(let w=0;w<6000;w++){let e=start(rnd(3)?'':['x^([1|2])','4^(-1)(x^(2)+z^(2))','(16+-x^(2)+-z^(2))^([1|2])','2^([x|z^(2)]+1)'][rnd(4)]);const h=[];
 for(let i=0;i<40;i++){const k=keys[rnd(keys.length)];h.push(k);let n;try{n=go(e,k)}catch(x){bad++;console.log('THROW',show(e),k,x.message);break}
  const p=E.parse(n.text); if(!bal(n.text)||p.e!==n.text.length||n.at<0||n.at>n.text.length||(n.sel&&n.sel[1]<=n.sel[0])){if(bad++<8)console.log('BROKEN',show(e),k,show(n));break}
  try{E.sign(n)}catch(x){bad++;console.log('SIGN',show(n),x.message)}
  e=n;}
 // every formula can be left by going right
 let r=e,c=0;for(;c<200;c++){const n=E.move(r,'right');if(!n)break;r=n}if(c>=200||r.at!==r.text.length||r.sel){if(bad++<12)console.log('STUCK',show(e),show(r),c)}
 // flips
 for(let i=0;i<e.text.length;i++){let s=E.touch({...e,sel:null},i);for(let g=0;s&&s.sel&&g<9;g++){const a=E.flip(s,D),b=a&&E.flip(a,D);if(a){flips++;if(b&&b.text===s.text)same++;else if(shown++<14)console.log('FLIP',show(s),'->',show(a),'->',b&&show(b))}s=E.touch(s,i)}}
}
console.log({bad,flips,same});
process.exit(bad ? 1 : 0);
