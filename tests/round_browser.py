"""Verify the offline gallery, optionally capture the README example."""
import os
from pathlib import Path
import sys

from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parents[1]
with sync_playwright() as api:
    browser = api.chromium.launch(executable_path=os.getenv("CHROMIUM"))
    page = browser.new_page(viewport={"width": 1440, "height": 900})
    page.goto((root / "web/round.html").as_uri())
    assert "shotface" not in (page.title() + page.inner_text("body")).lower()
    assert page.locator("section img").count() == 3
    assert page.locator("details img").count() == 3
    assert page.locator("#brew").get_attribute("src") == "faces/brew2.png"
    assert page.locator("output").inner_text() == "Red"
    assert page.locator("img").evaluate_all("imgs=>imgs.every(i=>i.naturalWidth===466 && i.naturalHeight===466)")
    if "--capture" in sys.argv:
        page.get_by_role("button", name="Red", exact=True).click()
        page.locator("#brew").evaluate("img=>img.decode()")
        page.locator("section").screenshot(path=root / "docs/shotface-175c.png")
    for i, button in enumerate(page.locator("button").all()):
        button.click()
        picture = page.locator("#brew")
        assert picture.get_attribute("src") == f"faces/brew{i}.png"
        picture.evaluate("img=>img.decode()")
        assert button.get_attribute("aria-pressed") == "true"
    page.locator("summary").click()
    assert page.locator("details img").last.is_visible()
    page.set_viewport_size({"width": 390, "height": 844})
    assert page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    page.get_by_role("link").click()
    assert page.locator("img").evaluate("img=>img.naturalWidth") == 466
    browser.close()
    print("Round gallery passed")
