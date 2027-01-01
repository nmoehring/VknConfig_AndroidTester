import sys,time
from playwright.sync_api import sync_playwright
with sync_playwright() as p:
    b=p.chromium.launch(args=['--use-gl=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist']);c=b.new_context(viewport={'width':412,'height':915},device_scale_factor=1.5);g=c.new_page();g.set_default_timeout(20000)
    log=[];g.on('console',lambda m:log.append(m.text[:300]) if m.type=='error' or 'GL' not in m.text and m.type=='warning' else None);g.on('pageerror',lambda e:log.append('PAGE '+str(e)[:600]))
    shot=lambda n:g.screenshot(path=f'/tmp/school-{n}.png')
    rows=lambda:g.evaluate("[document.getElementById('panelname').textContent,...[...document.querySelectorAll('#panelrows > *')].map(e=>e.textContent.slice(0,140))]")
    tap=lambda t:g.evaluate("t=>{const b=[...document.querySelectorAll('#panelrows button')].find(b=>b.textContent.startsWith(t));if(!b)throw new Error('no '+t);b.click()}",t)
    def school():
        g.goto('http://localhost:8131/index.html');g.wait_for_timeout(5000);g.evaluate("document.querySelector('[data-k=words] small')?.textContent==='ことば'") and not getattr(g,'en',0) and g.locator('[data-k=words]').first.click();g.en=1;g.wait_for_timeout(500)
        for q in("[data-k=menu]","#apps [data-p=animate]","#apps [data-p=school]"):g.evaluate("q=>document.querySelector(q).click()",q);g.wait_for_timeout(700)
        g.wait_for_timeout(4000)
    try:
        school();tap('A fresh brain');g.wait_for_timeout(500);tap('Town walk');g.wait_for_timeout(1500);tap('Put in the way');g.wait_for_timeout(800)
        print(g.evaluate("""()=>new Promise(d=>{const r=indexedDB.open('graphilator-minds');r.onsuccess=()=>{const s=r.result.transaction('minds','readwrite').objectStore('minds');s.getAll().onsuccess=e=>{const b=e.target.result[0];const q={balance:{rounds:2,lives:80},expect:{lives:12},copy:{rounds:2,lives:10},practise:{minutes:1,lives:16,seconds:5},test:{lives:8,seconds:5}};b.steps=b.steps.map(s=>({...s,...q[s.kind]}));s.put(b).onsuccess=()=>d(b.steps.length)}}})"""))
        school();print(rows());tap('Town walk 1');g.wait_for_timeout(2500);shot(1);tap('Start')
        for i in range(40):
            g.wait_for_timeout(8000);r=rows();
            if i%4==0 or r[0]!='Learning':print(i*8+8,r[:6])
            if i==12:shot(2)
            if r[0]!='Learning':break
        print(rows());shot(3);tap('Practise');g.wait_for_timeout(500);print(rows());
        try:tap('Go back');g.wait_for_timeout(1500);print('went back:',rows()[:6])
        except Exception as e:print(str(e)[:80]);g.click('#panelno')
        g.wait_for_timeout(500);tap('Copy it');g.wait_for_timeout(1500);print(rows()[0]);g.click('#panelno');g.wait_for_timeout(800);print(rows())
        g.click('#panelno');g.wait_for_timeout(2000);shot(4)
    except Exception as e:print('FAIL',str(e)[:600]);shot(9);print(rows())
    print(log[:12]);b.close()
