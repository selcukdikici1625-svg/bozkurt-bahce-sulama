"""Arayüzün uçtan uca testi: simülatörü açar, gerçek tarayıcıyla kullanır. Playwright gerekir."""
import os, subprocess, sys, time, pathlib
from playwright.sync_api import sync_playwright
kok = pathlib.Path(__file__).parent; cikti = pathlib.Path(os.environ.get("CIKTI", "/tmp/bbs")); cikti.mkdir(exist_ok=True)
sifre = os.environ.get("BBS_URETICI_SIFRE")
sim = subprocess.Popen(["./sim", "8097"] + ([] if sifre else ["--acik"]), cwd=kok, stdout=open(cikti / "sim.log", "w"))
time.sleep(1); hata = []
try:
    with sync_playwright() as p:
        t = p.chromium.launch(executable_path=os.environ.get("CHROME") or None, args=["--no-sandbox"])
        s = t.new_page(viewport={"width": 1280, "height": 800}); s.on("pageerror", lambda e: hata.append(str(e))); s.on("console", lambda m: hata.append(m.text) if m.type == "error" and "Failed to load resource" not in m.text else None)
        s.goto("http://localhost:8097/")
        if sifre:
            s.click("summary"); s.fill('[data-f=uret] [name=kullanici]', "selcukdikici"); s.fill('[data-f=uret] [name=sifre]', "yanlis"); s.click("button:has-text(\"Anahtar üret\")"); s.wait_for_selector("text=hatalı")
            s.fill('[data-f=uret] [name=sifre]', sifre); s.wait_for_timeout(1300); s.click("button:has-text(\"Anahtar üret\")"); s.wait_for_selector("#uretilen b"); s.click("button:has-text(\"Etkinleştir\")")
        s.fill('[data-f=giris] [name=sifre]', "12345678"); s.click("text=Giriş yap"); s.wait_for_selector(".plan svg")
        s.click("text=Sensörler"); s.click("text=Yeni cihaz ara"); s.wait_for_selector("tbody tr:nth-child(18)", timeout=15000); s.wait_for_timeout(9000); s.screenshot(path=cikti / "sensor.png", full_page=True)
        s.click("text=Aramayı bitir"); s.click("tbody tr:nth-child(16) button"); s.wait_for_selector("text=kalibrasyonu"); s.fill('[name=ad]', "Domates toprak"); s.fill("[name=ip]", "10.0.2.15"); s.click("dialog .ana"); s.wait_for_selector("td:has-text('10.0.2.15')")
        s.click("nav >> text=Vanalar"); s.click('[data-a=programla][data-v="0"]'); s.fill("[name=ad]", "Domates damlama"); s.select_option("[name=debi]", "0"); s.check("[name=paktif]"); s.fill("[name=bas]", "00:00"); s.fill("[name=bit]", "00:00"); s.check("[name=k0]"); s.fill("[name=a0]", "60"); s.fill("[name=u0]", "80"); s.wait_for_timeout(200); s.keyboard.press("Tab"); assert "%80 olunca" in s.inner_text(".ozet"); s.screenshot(path=cikti / "program.png"); s.click("dialog .ana"); s.wait_for_selector("section:has-text('Domates damlama').ac", timeout=8000)
        s.click('[data-a=programla][data-v="9"]'); s.select_option("[name=debi]", "9"); s.click("dialog .ana"); s.wait_for_timeout(1500); s.click('[data-a=ac][data-v="9"]'); s.click('[data-a=ac][data-v="2"]'); s.click('[data-a=ac][data-v="10"]'); s.wait_for_timeout(1500); s.screenshot(path=cikti / "cikis.png", full_page=True)
        s.click("nav >> text=Ayarlar"); s.click("text=WiFi ağlarını tara"); s.click("text=Ev Agi"); assert s.input_value('[data-f=sta] [name=ssid]') == "Ev Agi"
        s.click("summary:has-text('SMS')"); s.check('[data-f=sms] [name=aktif]'); s.fill('[data-f=sms] [name=no0]', "+905551112233"); s.click('[data-f=sms] .ana'); s.wait_for_timeout(800)
        s.click("summary:has-text('Sistem WiFi')"); s.fill('[data-f=ap] [name=sifre]', "yenisifre99"); s.click('[data-f=ap] .ana'); s.wait_for_selector("text=Şifre dağıtılıyor"); s.screenshot(path=cikti / "ayar.png", full_page=True); s.wait_for_selector("text=Şifre dağıtılıyor", state="detached", timeout=40000)
        s.click("nav >> text=Canlı"); s.wait_for_selector("text=Yerleşimi düzenle"); s.wait_for_selector(".alarm.s2", timeout=40000)
        s.click("text=Yerleşimi düzenle"); g = s.locator('g[data-t=c][data-i="0"]').bounding_box(); s.mouse.move(g["x"] + g["width"]/2, g["y"] + 20); s.mouse.down(); s.mouse.move(g["x"] + 120, g["y"] - 120, steps=6); s.mouse.up(); s.wait_for_timeout(2500); s.click("text=Yerleşimi kaydet"); s.wait_for_selector("text=Yerleşimi düzenle"); s.wait_for_timeout(500); s.screenshot(path=cikti / "canli.png")
        s.click("text=Monitör görünümü"); s.set_viewport_size({"width": 1920, "height": 1080}); s.wait_for_selector(".izlealan .plan svg", timeout=1500); s.wait_for_timeout(2500); s.screenshot(path=cikti / "izle.png"); s.click('[data-a=izleKapat]'); s.set_viewport_size({"width": 800, "height": 1280}); s.click("nav >> text=Alarmlar"); s.wait_for_timeout(400); s.screenshot(path=cikti / "alarm.png"); s.click('[data-a=durdur]'); s.wait_for_timeout(600)
        s.click("nav >> text=Vanalar"); s.wait_for_selector("text=Acil durdurma etkin"); assert s.locator("section.ac").count() <= 1; s.click("text=Sistemi devam ettir")
        s.set_viewport_size({"width": 390, "height": 844}); s.click("nav >> text=Canlı"); s.wait_for_timeout(500); s.screenshot(path=cikti / "tel.png"); assert s.evaluate("document.documentElement.scrollWidth<=innerWidth"), "yatay taşma"
        t.close()
finally:
    sim.kill()
log = (cikti / "sim.log").read_text(); assert "su akmiyor" in log, "akış SMS'i yok"
assert not hata, hata; print("Arayüz testi tamam"); print(log.strip().splitlines()[-1])
