// Dependency-free test of the interactions in the self-contained results page.
const assert=require("node:assert/strict"), fs=require("node:fs"), path=require("node:path"), vm=require("node:vm");
const base=path.resolve(__dirname,"../Results");
const read=n=>fs.readFileSync(path.join(base,n),"utf8");
const html=read("index.html"), code=html.split("<script>")[1].split("</script>")[0];
const items={}, g={};
for (const method of ["scale","fillText","fillRect","beginPath","stroke","fill","lineTo","moveTo","arc"]) g[method]=()=>{};
function element(){return {clientWidth:948,clientHeight:230,children:[],append(x){this.children.push(x)},
    style:{setProperty(k,v){this[k]=v}},getContext(){return g},click(){this.onclick()},setAttribute(k,v){this[k]=v}}}
for(const [,name] of html.matchAll(/ id="([^"]+)"/g))items[name]=element();
const doc={getElementById(k){return items[k]},createElement:element};
items.workload.value="sight2";items.scene.value=20;items.angle.value=0;items.hz.value=60;items.rate.value=15;items.time.value=180;items.time.max=360;
vm.runInNewContext(read("measurements.js")+code,{document:doc,devicePixelRatio:1,addEventListener:()=>{}});
assert.equal(items.trials.children.length,7);
for(const trial of items.trials.children){
    trial.click();
    assert.equal(items.trials.children.filter(b=>b["aria-pressed"]==="true").length,1);
    for(const hz of [15,30,60,120]){
        items.hz.value=hz;items.hz.onchange();
        assert.equal(items.time.max,hz*6);
        for(const t of [0,1.2,3,6]){
            items.time.value=Math.round(t*hz);items.time.oninput();
            for(const k of ["peakA","peakB","na","ar"])assert.ok(/^[\d.]+ cm$/.test(items[k].textContent));
        }
    }
}
for(const [j,m] of items.metrics.children.entries()){
    m.click();
    assert.equal(parseInt(items.fieldWins.textContent),j?23:24);
    for(let i=0;i<24;i++){
        items.scene.value=i;items.scene.oninput();
        assert.equal(items.sceneName.textContent,"布局 "+String(i).padStart(2,"0"));
        assert.equal(parseFloat(items.fieldA.textContent)>parseFloat(items.fieldB.textContent),!(j&&i===20));
    }
}
for(const rate of [10,15,30,60,120]){
    items.rate.value=rate;items.rate.onchange();
    assert.match(items.counts.innerHTML,/363 \/ 363/);
    assert.equal(items.methods.children.length,3);
    for(const method of items.methods.children){
        method.click();
        for(const angle of [-60,-38,0,38,60]){
            items.angle.value=angle;items.angle.oninput();
            assert.equal(items.degrees.textContent,angle+"°");
            assert.equal((items.radialRows.innerHTML.match(/ cm<\/span>/g)||[]).length,5);
            if(method.textContent==="ArcEdge"){
                assert.equal((items.radialRows.innerHTML.match(/命中/g)||[]).length,3);
                assert.equal((items.radialRows.innerHTML.match(/正确落空/g)||[]).length,2)
            }
        }
    }
}
for(const b of items.pairs.children){
    b.click();
    for(const side of ["left","right"]){
        const p=path.join(base,items[side].src);
        if(!process.argv.includes("--data-only"))assert.ok(fs.statSync(p).size>15000,p);
    }
}
for(const t of [0,1,37,81,100]){items.split.value=t;items.split.oninput();assert.equal(items.compare.style["--pos"],t+"%")}
if(!process.argv.includes("--data-only")){
    for(const [,target] of html.matchAll(/(?:src|href)="([^"#]+)"/g))assert.ok(fs.existsSync(path.join(base,target)),target);
}
for(const t of ["sight2","sight4","sight5","sight6","sight7","sight8","sight9","edge8","edge32","edge128"]){
    items.workload.value=t;items.workload.onchange();
    const chart=items["timing-rows"].innerHTML;
    assert.equal(chart.match(/class="timing-row"/g).length,7);
    assert.equal(chart.match(/class="railline/g).length,t.startsWith("sight")?14:7);
    assert.ok(!/(NaN|Infinity|undefined)/.test(chart+items["timing-median"].innerHTML));
    assert.ok(items["timing-median"].innerHTML.includes(t.startsWith("sight")?"ArcSight":"ArcEdge"));
}
console.log("PASS: 10 timing conditions over seven runs, 28 camera runs, 112 playhead positions, 48 layout checks, 5 melee rates, 75 radial selections, two comparison pairs and all slider stops");
