"""Optional headless check of the *embedded* pages; called from test_lighting_joint.py.
No web server. The three tested endpoints use raw C++ response bodies exclusively.
"""
import gzip
import re
import shutil
import sys
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]


def check_packed(temp, transcript, screenshots, run):
    from playwright.sync_api import sync_playwright, expect
    rows = {}
    for line in transcript.read_text(encoding="utf8").splitlines():
        case, endpoint, status, raw = line.split("\t")
        rows[case, endpoint] = (int(status),raw)
    if screenshots:
        screenshots.mkdir(exist_ok=True, parents=True)
    with sync_playwright() as pw:
        browser = pw.chromium.launch(headless=True, args=["--disable-background-networking"])
        try:
            for lang, source in [("en","dashboard_source.html"),("zh-CN","zh-CN/dashboard_source_zh-CN.html")]:
                folder = temp / lang
                (folder / "tools").mkdir(parents=True)
                shutil.copyfile(ROOT / source, folder / "dashboard_source.html")
                shutil.copyfile(ROOT / "tools/build_dashboard.py", folder / "tools/build_dashboard.py")
                run(folder,sys.executable,"-B","-X","utf8","tools/build_dashboard.py")
                header = (folder / "index_html.h").read_text(encoding="utf8")
                data = bytes.fromhex("".join(re.findall(r"0x([0-9A-Fa-f]{2})",header)))
                assert 0 < len(data) < 100000
                html = gzip.decompress(data).decode("utf8")
                if lang=="en":
                    # Compare the actual page, not compressor-specific gzip metadata.
                    stored=(ROOT/"index_html.h").read_text(encoding="utf8")
                    old=bytes.fromhex("".join(re.findall(r"0x([0-9A-Fa-f]{2})",stored)))
                    assert gzip.decompress(old).decode("utf8")==html, "Regenerate tracked index_html.h"
                context = browser.new_context(viewport={"width":390,"height":844}, service_workers="block")
                try:
                    exercise(context,lang,html,rows,screenshots,expect)
                finally:
                    context.close()
        finally:
            browser.close()


def exercise(context, lang, html, rows, screenshots, expect):
    page=context.new_page()
    page.set_default_timeout(6500)
    cn=lang=="zh-CN"
    unknown, idle, active=("未知","空闲","会话中") if cn else ("Unknown","Idle","Active")
    note="未知不等于空闲" if cn else "Unknown does not mean idle"
    seen=set()
    errors=[]
    posts=[]
    current="no_session_data"
    page.on("pageerror",lambda e: errors.append(str(e)))

    def handle(route):
        nonlocal current
        req=route.request
        url=urlsplit(req.url)
        path=url.path
        if url.hostname!="preview.invalid":
            errors.append("Unexpected host: "+url.hostname)
            return route.abort()
        if req.method!="GET":
            posts.append((path,req.method,url.query))
        if path=="/":
            return route.fulfill(status=200,content_type="text/html; charset=utf-8",body=html)
        if path in ("/api/lighting/stats","/api/summon/monitor"):
            if current=="lost":
                return route.abort()
            kind="lights" if path.endswith("/stats") else "session"
            seen.add((current,kind))
            code,raw=rows[current,kind]
            return route.fulfill(status=code,content_type="application/json",body=raw,
                                 headers={"X-Fixture-Row":current,"Cache-Control":"no-store"})
        if path=="/api/lighting/update":
            if url.query=="rearFogStrobe=0":  # lose the reply, don't invent a JSON error
                current="lost"
                return route.abort()
            if url.query=="highBeamStrobe=0":
                write,current="high_off_while_blocked","recovered"
            elif url.query=="rearFogStrobe=1":
                write,current="fog_on","fog_saved"
            elif url.query=="highBeamStrobe=1":
                write,current="both_on","both_saved"
            else:
                errors.append("Unexpected update "+url.query)
                return route.abort()
            code,raw=rows[write,"write"]
            return route.fulfill(status=code,content_type="application/json",body=raw)
        # Only unrelated boot resources are stubbed.
        if path.startswith("/fonts/") or path.endswith((".png",".ico")):
            return route.fulfill(status=204)
        init={"/api/profile/status":{"profile":3,"topology":2,"turn":1,"setupMode":False,
                                     "nvsError":False,"bodyControlsSupported":True},
              "/api/features/status":{"lab":False,"s3xy":False,"doorCancel":False},
              "/api/driver-monitoring/config":{"enabled":False,"supported":True},
              "/api/isa-suppression/config":{"enabled":False,"supported":True}}
        return route.fulfill(status=200,json=init.get(path,{}))

    context.route("**/*",handle)
    page.goto("http://preview.invalid/",wait_until="domcontentloaded")
    page.wait_for_function("universalBootReady===true")
    page.locator('button.navbtn[data-page="settings"]').click()
    page.locator("#lightingSettingsRow").click()
    panel=page.locator("#panelLighting")
    high=page.locator("#lightingHighStrobe")
    fog=page.locator("#lightingRearFog")
    state=page.locator("#summonMonitorState")
    expect(panel).to_be_visible()
    expect(page.locator("#summonMonitor")).to_contain_text(note)
    assert page.locator("#eapNrState").count()==1
    assert not page.locator("#summonMonitor :is(button,input,select,a,form)").count()
    for case,expected,blocked in [("no_session_data",unknown,False),("both_fresh_idle",idle,False),
                                  ("at_first_expiry",unknown,False),("session_active",active,True),
                                  ("usb_hold",unknown,True),("off_saved",idle,False)]:
        current=case
        # Wait for both network responses, not just an already visible placeholder.
        def matches(r,suffix):
            return r.url.endswith(suffix) and r.headers.get("x-fixture-row")==case
        with page.expect_response(lambda r:matches(r,"/api/lighting/stats")), \
             page.expect_response(lambda r:matches(r,"/api/summon/monitor")):
            pass
        expect(state).to_have_text(expected)
        expect(page.locator("#summonMonitorDistance")).to_have_text(unknown)
        assert (case,"lights") in seen and (case,"session") in seen
        for control in (high,fog):
            expect(control).not_to_be_checked()
            if blocked:
                expect(control).to_be_disabled()
            else:
                expect(control).to_be_enabled()
        assert not posts and panel.evaluate("e=>e.scrollWidth<=e.clientWidth+1")
        if screenshots and case in ("no_session_data","both_fresh_idle"):
            page.screenshot(path=str(screenshots/(lang+"-"+case+".png")))
        print("Chromium",lang,case,expected,"blocked",blocked,"distance",unknown)
    fog.locator("..").click()
    expect(fog).to_be_checked()
    expect(high).to_be_enabled()
    high.locator("..").click()
    expect(high).to_be_checked()
    expect(fog).to_be_enabled()
    current="preview_running"
    for key in ("#lightingHighState","#lightingFogState"):
        expect(page.locator(key)).to_contain_text("预览中" if cn else "Preview running")
    current="interrupted"
    expect(state).to_have_text(active)
    expect(page.locator("#lightingHighState")).to_contain_text("受限" if cn else "Blocked")
    fog.locator("..").click()
    expect(page.locator("#lightingStatus")).to_contain_text("上次写入未确认" if cn else "Last update not confirmed")
    expect(state).to_have_text(unknown)
    assert fog.evaluate("e=>e.indeterminate")
    if screenshots:
        page.screenshot(path=str(screenshots/(lang+"-unconfirmed.png")))
    current="fog_off_readback"
    expect(state).to_have_text(active)
    expect(high).to_be_checked()
    expect(fog).to_be_disabled()
    expect(fog).not_to_be_checked()
    high.locator("..").click()
    expect(state).to_have_text(idle)
    expect(fog).not_to_be_checked()
    expect(high).not_to_be_checked()
    panel.locator(".backbtn").click()
    expect(page.locator("#lightingSettingsRow")).to_be_visible()
    assert posts==[("/api/lighting/update","POST",q) for q in
                   ("rearFogStrobe=1","highBeamStrobe=1","rearFogStrobe=0","highBeamStrobe=0")],posts
    assert not errors,errors
    print("PASS packed Chromium",lang,note,"; POSTs:",posts)
