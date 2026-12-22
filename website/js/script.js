document.querySelectorAll('.code button').forEach(b=>b.onclick=async()=>{
  try{await navigator.clipboard.writeText(b.previousElementSibling.textContent);b.textContent='Copied'}catch{b.textContent='Select and copy manually'}
  setTimeout(()=>b.textContent='Copy',1500)});
if('IntersectionObserver' in window){document.documentElement.classList.add('js');
  const o=new IntersectionObserver(es=>es.forEach(e=>e.isIntersecting&&e.target.classList.add('in')));
  document.querySelectorAll('.r').forEach(s=>o.observe(s))}
const g=document.getElementById('bits');
if(g){const msg='larp',bits=[...msg].map(c=>c.charCodeAt(0).toString(2).padStart(8,'0')).join('');
  const cells=[...bits].map(b=>{const v=(60+Math.random()*180&254)|+b,s=document.createElement('span');s.textContent=v;g.append(s);return s});
  const btn=document.getElementById('reveal'),out=document.getElementById('out'),first=out.textContent;
  btn.onclick=()=>{const on=btn.getAttribute('aria-pressed')!=='true';btn.setAttribute('aria-pressed',on);
    cells.forEach((c,i)=>{c.style.transitionDelay=i*25+'ms';c.classList.toggle('on',on&&bits[i]==='1')});
    btn.textContent=on?'Hide it again':'Reveal the message';
    out.textContent=on?'Odd values are 1, even are 0. Each row of eight spells one letter: '+msg+'.':first}}