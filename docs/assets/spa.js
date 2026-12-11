(() => {
 "use strict";
 const root=new URL("./",location.href);
 const sidebar=document.getElementById("app-sidebar");
 const slot=document.getElementById("pageSlot");
 const titleEl=document.getElementById("pageTitle");
 const leadEl=document.getElementById("pageLead");
 const crumbEl=document.getElementById("pageCrumb");
 const metaEl=document.getElementById("pageMeta");
 const loadingEl=document.getElementById("pageLoading");
 const searchEl=document.getElementById("navSearch");
 const emptyEl=document.getElementById("navNoResults");
 const known=new Set(["index.html","reference.html","tutorial/index.html","tutorial/chapter-00.html","tutorial/chapter-00-5.html","tutorial/chapter-01.html","tutorial/chapter-02.html","tutorial/chapter-03.html","tutorial/chapter-04.html","tutorial/chapter-05.html","tutorial/chapter-06.html","tutorial/chapter-07.html","tutorial/chapter-08.html","tutorial/chapter-09.html","tutorial/chapter-10.html","tutorial/chapter-11.html","tutorial/appendices.html"]);
 let active="index.html",sequence=0;
 const homeMarkup=slot.innerHTML;

 function route(){const p=new URLSearchParams(location.search).get("page")||"index.html";return known.has(p)?p:"index.html";}
 function setActive(p){sidebar.querySelectorAll("[data-page]").forEach(a=>{const yes=a.dataset.page===p;a.classList.toggle("active",yes);if(yes)a.setAttribute("aria-current","page");else a.removeAttribute("aria-current")});}
 function address(p,hash="",replace=false){const u=new URL(root.href);if(p!=="index.html")u.searchParams.set("page",p);if(hash)u.hash=hash;const op=replace?"replaceState":"pushState";history[op]({page:p},"",u.pathname+u.search+u.hash);}
 function internalize(container,from){
  container.querySelectorAll("a[href]").forEach(a=>{
   const raw=a.getAttribute("href");if(!raw||/^(https?:|mailto:|tel:|javascript:)/i.test(raw))return;
   let u;try{u=new URL(raw,new URL(from,root))}catch{return;}
   if(u.origin!==root.origin||!u.pathname.startsWith(root.pathname))return;
   const p=decodeURIComponent(u.pathname.slice(root.pathname.length))||"index.html";
   if(!known.has(p))return;
   if(u.hash&&p===from){a.setAttribute("href",u.hash);return;}
   a.dataset.page=p;a.dataset.hash=u.hash.slice(1);
   a.href=root.pathname+(p==="index.html"&&!u.hash?"":"?page="+encodeURIComponent(p))+u.hash;
  });
 }
 function showHome(hash=""){
  active="index.html";setActive(active);
  titleEl.textContent="Aether Engine Documentation";
  leadEl.textContent="A complete technical reference and step-by-step Vulkan learning course for the Aether engine.";
  crumbEl.textContent="Home";
  metaEl.innerHTML='<span class="meta-tag red">C++20 · Vulkan · SDL3</span><span class="meta-tag">Early development</span>';
  slot.innerHTML=homeMarkup;
  internalize(slot,"index.html");loadingEl.hidden=true;document.title="Aether Engine Documentation";scroll(hash);
 }
 function scroll(hash){if(hash){const e=document.getElementById(decodeURIComponent(hash));if(e)e.scrollIntoView({behavior:"smooth",block:"start"});else window.scrollTo({top:0,behavior:"instant"});}else window.scrollTo({top:0,behavior:"instant"});}
 function errorBox(p,status,message){
  slot.innerHTML='<div class="page-error"><h2>Unable to load this page</h2><p>Route <code>'+p.replace(/[&<>"]/g,"")+'</code> could not be loaded'+(status?' (HTTP '+status+')':'')+'.</p><p>'+message+'</p><p><a href="index.html" data-page="index.html">Return to documentation home</a>.</p></div>';
  internalize(slot,"index.html");
 }
 async function showPage(p,opts={}){
  if(!known.has(p))p="index.html";
  if(p==="index.html"){if(opts.push)address(p,opts.hash||"");showHome(opts.hash||"");return;}
  const id=++sequence;active=p;setActive(p);if(opts.push)address(p,opts.hash||"");
  if(location.protocol==="file:"){loadingEl.hidden=true;errorBox(p,"","Open a local server with <code>python3 -m http.server 8000 --directory docs</code>, then browse to <code>http://localhost:8000/</code>. Browsers block cross-file fetch requests from <code>file://</code>.");return;}
  loadingEl.hidden=false;slot.innerHTML="";
  try{
   const res=await fetch(new URL(p,root).href,{cache:"no-cache"});
   if(!res.ok){if(id===sequence){loadingEl.hidden=true;errorBox(p,res.status,"Check that the file exists in the <code>docs/</code> folder.");}return;}
   const doc=new DOMParser().parseFromString(await res.text(),"text/html");
   const sourceTitle=doc.querySelector(".page-title"),sourceLead=doc.querySelector(".page-lead"),sourceArticle=doc.querySelector("article.page-content"),sourceNav=doc.querySelector("nav.chapter-nav");
   if(!sourceArticle){if(id===sequence){loadingEl.hidden=true;errorBox(p,"","The file has no <code>article.page-content</code> section.");}return;}
   if(id!==sequence)return;
   titleEl.textContent=sourceTitle?.textContent.trim()||p;
   leadEl.textContent=sourceLead?.textContent.trim()||"";
   crumbEl.textContent=p==="reference.html"?"Technical reference":p==="tutorial/index.html"?"Tutorial overview":p==="tutorial/appendices.html"?"Tutorial appendices":"Tutorial";
   metaEl.innerHTML='<span class="meta-tag red">Aether · C++20 · Vulkan</span><span class="meta-tag">Documentation</span>';
   const article=document.createElement("article");article.className="page-content";article.innerHTML=sourceArticle.innerHTML;
   internalize(article,p);slot.replaceChildren(article);
   if(sourceNav){const n=document.createElement("nav");n.className="chapter-nav";n.innerHTML=sourceNav.innerHTML;internalize(n,p);slot.append(n);}
   loadingEl.hidden=true;document.title=titleEl.textContent+" · Aether Engine";scroll(opts.hash||"");
   if(window.mermaid&&article.querySelector(".mermaid")){window.mermaid.initialize({startOnLoad:false,theme:"dark",securityLevel:"strict",themeVariables:{primaryColor:"#40191e",primaryTextColor:"#f4ecee",primaryBorderColor:"#ed343d",lineColor:"#d56d76",secondaryColor:"#262024",tertiaryColor:"#1b191b",fontFamily:"Inter,system-ui,sans-serif"}});window.mermaid.run({querySelector:"#pageSlot .mermaid"}).catch(()=>{});}
  }catch(e){if(id===sequence){loadingEl.hidden=true;errorBox(p,"",e instanceof Error?e.message:"Network error.");}}
 }
 document.addEventListener("click",e=>{const a=e.target.closest("a[data-page]");if(!a||e.metaKey||e.ctrlKey||e.shiftKey||e.altKey)return;e.preventDefault();showPage(a.dataset.page||"index.html",{push:true,hash:a.dataset.hash||""});});
 window.addEventListener("popstate",()=>showPage(route(),{hash:location.hash.slice(1)}));
 searchEl?.addEventListener("input",()=>{const q=searchEl.value.trim().toLowerCase();let shown=0;sidebar.querySelectorAll(".nav-group").forEach(g=>{let any=false;g.querySelectorAll(".nav-link").forEach(a=>{const yes=a.textContent.toLowerCase().includes(q);a.hidden=!yes;if(yes){any=true;shown++;}});g.hidden=!any;});if(emptyEl)emptyEl.hidden=shown>0;});
 const initial=route();if(initial==="index.html"){internalize(slot,"index.html");setActive(initial);}else showPage(initial,{hash:location.hash.slice(1)});
})();