document.querySelectorAll('.code button').forEach(b=>b.onclick=async()=>{
  try{await navigator.clipboard.writeText(b.previousElementSibling.textContent);b.textContent='Copied'}catch{b.textContent='Select and copy manually'}
  setTimeout(()=>b.textContent='Copy',1500)});
