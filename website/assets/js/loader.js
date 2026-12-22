const done=()=>document.getElementById('loader').classList.add('done');
document.readyState==='complete'?done():addEventListener('load',done);
