"""Run with Python and Playwright. Pass --capture to refresh README illustrations."""
import os
import subprocess
import time
import socket
from pathlib import Path
import sys

from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
with sync_playwright() as api:
    browser = api.chromium.launch(executable_path=os.getenv("CHROMIUM"))
    page = browser.new_page()
    page.set_default_timeout(2500)
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    for w,h in [(800,480),(480,320),(1280,720)]:
        page.set_viewport_size({"width": w, "height": h})
        page.goto((root/"web/index.html").as_uri())
        assert "shotface" not in (page.title() + page.inner_text("body")).lower()
        assert page.inner_text("#source") == "DEMO"
        assert page.locator("footer > *").evaluate_all(
            "items => items.map(item => item.id)") == ["units", "info", "recent"]
        assert ":" not in page.inner_text("header")
        if "--capture" in sys.argv and w != 1280:
            page.screenshot(path=root/f"docs/panel-{w}.png")
        for selector in ("#face","#meter","footer","header","main"):
            assert page.locator(selector).evaluate(
                "e=>e.scrollWidth<=e.clientWidth+1 && e.scrollHeight<=e.clientHeight+1"), selector
        page.click("#finish")
        assert page.locator("header").evaluate("e=>getComputedStyle(e).backgroundColor") == "rgb(186, 216, 228)"
        if "--capture" in sys.argv and w==800:
            page.screenshot(path=root/"docs/blue.png")
        for _ in range(5):
            page.click("#finish")
        page.click("#face")
        page.click("#clock")
        page.wait_for_timeout(230)
        page.click("#face")
        assert page.inner_text("#count") == "04" and not page.is_visible("#sleep")
        page.click("#units")
        assert "°F" in page.inner_text("#coffee")
        page.click("#info")
        assert "199.4" in page.inner_text("#steam")
        page.click("#recent")
        assert page.locator(".entry").count() == 4
        page.click("#history")
        page.click("#clock")
        assert page.is_visible("#time")
        if "--capture" in sys.argv and w == 800:
            page.screenshot(path=root/"docs/clock.png")
        page.click("#sleep")
        assert page.is_visible("#heading")
    # Drive the same rendering path as a Bluetooth subscription.
    page.evaluate('receive({link:"Bluetooth",mode:"StandBy",elapsed:null,history:[]})')
    assert page.is_visible("#time")
    page.evaluate('receive({link:"Bluetooth",mode:"BrewingMode",elapsed:null,history:[]})')
    assert not page.is_visible("#sleep")
    assert page.inner_text("#coffee") == "—" and page.inner_text("#count") == "00"
    page.evaluate('receive({link:"Bluetooth",mode:"BrewingMode",elapsed:18.1,history:[]})')
    assert page.inner_text("#major") == "18"
    assert ":" not in page.inner_text("header")
    page.click("#face")
    assert page.inner_text("#heading").lower() == "brewing"
    page.evaluate('receive({link:"Bluetooth",mode:"BrewingMode",elapsed:null,history:[]})')
    assert page.inner_text("#major") == "00"
    page.click("#recent")
    assert "No completed shots" in page.inner_text("#records")
    page.evaluate('receive({link:"Bluetooth",mode:"BrewingMode",elapsed:null,history:[28.3]})')
    assert "28.3 s" in page.inner_text("#records")
    page.click("#history")
    assert page.inner_text("#major") == "28" and page.inner_text("#count") == "01"
    page.click("#recent")
    page.evaluate('receive({link:"Offline",elapsed:null,history:[28.3]})')
    assert not page.is_visible("#history")
    # Smoke-test the loopback web server and actual event stream, with no
    # pairing file or radio. A server restart mustn't start the timer.
    with socket.socket() as sock:
        sock.bind(("127.0.0.1",0))
        port = sock.getsockname()[1]
    server = subprocess.Popen([sys.executable,"-c",
        "import shotface as s; s.web.run_app(s.app_for(s.Panel()),host='127.0.0.1',port="+str(port)+")"],
        cwd=root)
    try:
        for _ in range(50):
            try:
                with socket.create_connection(("127.0.0.1",port),timeout=.2):
                    break
            except OSError:
                time.sleep(.1)
        response = page.goto(f"http://127.0.0.1:{port}/")
        assert response.headers["cache-control"] == "no-cache"
        page.get_by_text("Searching · Tap for timer").wait_for()
        page.click("#sleep")
        page.click("#face")
        page.wait_for_timeout(1250)
        assert page.inner_text("#major")=="01"
        page.click("#face")
        assert page.inner_text("#heading").lower()=="manual result"
    finally:
        server.terminate()
        try:
            server.wait(timeout=8)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait()
            raise
    assert not errors, errors
    print("Browser tests passed")
    browser.close()
