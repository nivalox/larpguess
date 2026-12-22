if('IntersectionObserver' in window){document.documentElement.classList.add('js');
  const o=new IntersectionObserver(es=>es.forEach(e=>e.isIntersecting&&e.target.classList.add('in')));
  document.querySelectorAll('.r').forEach(s=>o.observe(s))}
