// A holiday theme is on from 3 days before to 3 days after the day (visitor's clock).
// Preview any of them with ?holiday=halloween (or ?holiday=none).
(()=>{
  const easter=y=>{const a=y%19,b=y/100|0,c=y%100,h=(19*a+b-(b/4|0)-((b-((b+8)/25|0)+1)/3|0)+15)%30,
    l=(32+2*(b%4)+2*(c/4|0)-h-c%4)%7,m=(a+11*h+22*l)/451|0,n=h+l-7*m+114;return [n/31|0,n%31+1]};
  const thanks=y=>[11,22+(11-new Date(y,10,1).getDay())%7];
  const list={newyear:['🎆 Happy New Year! 🎆',()=>[1,1]],valentine:['💘 Happy Valentine\u2019s Day! 💘',()=>[2,14]],
    easter:['🐣 Happy Easter! 🐣',easter],halloween:['🎃 Happy Halloween! 🎃',()=>[10,31]],
    thanksgiving:['🦃 Happy Thanksgiving! 🦃',thanks],christmas:['🎄 Merry Christmas! 🎁',()=>[12,25]]};
  const day=(y,m,d)=>Date.UTC(y,m-1,d)/864e5;
  const find=now=>{const y=now.getFullYear(),t=day(y,now.getMonth()+1,now.getDate());
    return Object.keys(list).find(k=>[y-1,y,y+1].some(v=>Math.abs(t-day(v,...list[k][1](v)))<=3))};
  if(typeof module!=='undefined'){module.exports=find;return}
  const id=new URLSearchParams(location.search).get('holiday')||find(new Date());
  if(!list[id])return;
  document.documentElement.dataset.holiday=id;
  addEventListener('DOMContentLoaded',()=>{
    const p=document.createElement('p');p.className='greeting';p.textContent=list[id][0];
    document.querySelector('main').prepend(p);
    if(id==='christmas')document.querySelectorAll('link[rel="icon"],.logo img').forEach(e=>e[e.href!==undefined?'href':'src']='assets/img/larpmas.png');
    const meta=document.querySelector('meta[name="theme-color"]');
    meta.content=getComputedStyle(document.documentElement).getPropertyValue('--bg').trim();
  });
})();
