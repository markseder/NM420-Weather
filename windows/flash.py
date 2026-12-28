"""Windows bench installer. Run only on an unencrypted NM-EPD-420 v1.0 without LoRa."""
import sys, subprocess, time, hashlib, re
from pathlib import Path
from serial.tools.list_ports import comports
from serial import Serial

root=Path(__file__).resolve().parent
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
def known_app(dump,full):
    if dump[0x8000:0x8c00]!=full[0x8000:0x8c00] or dump[0xe000:0x10000]!=full[0xe000:0x10000]: return False
    return any(hashlib.sha256(dump[65536:end]).hexdigest()==digest for end,digest in [(1428880, '9856f43c1552e903867dec146f4db1d50cdec6b626e98dcbf7af907c07ccfd3c'), (1457472, '100e273f80d1c80c079c23f9f8a856eeeb6a43843318e1f58f3b34527dafc4bb'), (1508800, 'ad26642c070efa1c423f189b15b0798d752f76080debe942d49c280b1ea7f200'), (1511120, '4c2f79fcfa2b1e96319ca9f81914db042847fe6b239432bbe5ce809a59b7394b'), (1402576, '8f200d12bd71f398dd34bfdc5fb86f9eee38aeb5671e9ef4f5cb72bb4ab83175')])
def main():
    offset="0"
    for p in comports():
        print(p.device, p.description)
    port=input("COM port (for example COM5): ").strip().upper()
    if not re.fullmatch(r"COM[0-9]+",port):
        raise SystemExit("Invalid port")
    mode=input("1 = backup + install, 2 = restore, 3 = USB monitor: ").strip()
    def run(*args):
        result=subprocess.run([sys.executable,"-m","esptool","--chip","esp32s3","--port",port,
                              "--baud","460800","--after","no_reset" if args[0] in ("read_flash","write_flash") else "hard_reset",*map(str,args)],stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT,text=True,errors="replace")
        print(result.stdout[-900:])
        if result.returncode:
            raise SystemExit("Stopped. Check port, BOOT/RESET and cable.")
        time.sleep(2)
        return result.stdout
    if mode=="3":
        with Serial(port,115200,timeout=1) as s:
            while True:
                msg=s.readline()
                if msg: print(msg.decode(errors="replace").strip())
    if mode not in ("1","2"): return
    print("NM-EPD-420 v1.0 only. NO LoRa. Close all serial monitors.")
    info=run("flash_id")
    if not re.search(r"Detected flash size:\s*16MB",info,re.I):
        raise SystemExit("16 MB flash not confirmed")
    mac=re.search(r"MAC:\s*([0-9a-f:]{17})",info,re.I)
    if not mac: raise SystemExit("Cannot identify board")
    folder=Path.home()/"NM420-v2-backups"/mac.group(1).replace(":","")
    folder.mkdir(parents=True,exist_ok=True)
    if mode=="1":
        from tempfile import mkdtemp
        folder=Path(mkdtemp(prefix=time.strftime("%Y%m%d-%H%M%S-"),dir=folder))
    else:
        choices=[f for f in [folder]+sorted(folder.iterdir(),reverse=True) if f.is_dir() and (f/"original.bin").is_file() and (f/"original.sha256").is_file()]
        if not choices: raise SystemExit("No complete backup found")
        for i,f in enumerate(choices,1): print(i, f)
        n=input("Select backup number or Enter to cancel: ").strip()
        if not n.isdigit() or not 1<=int(n)<=len(choices): return
        folder=choices[int(n)-1]
    backup=folder/"original.bin"
    sha=folder/"original.sha256"
    print("Backup:",backup)
    if mode=="1":

        image=root/"NM420_Weather_25_full.bin"
        if digest(image)!=(root/"SHA256.txt").read_text().split()[0]:
            raise SystemExit("Firmware checksum failed")
        if backup.exists() or sha.exists():
            raise SystemExit("Existing backup protected. Move both backup files before a new install.")
        print("Reading and verifying 16 MB. Please wait several minutes.")
        temp=folder/"incomplete.bin"
        run("read_flash","0","0x1000000",temp)
        if temp.stat().st_size!=16777216: raise SystemExit("Incomplete backup")
        run("verify_flash","0",temp)
        temp.rename(backup)
        sha.write_text(digest(backup))
        full=image.read_bytes()
        if known_app(backup.read_bytes(),full):
            offset="0x10000"
            image=folder/"Weather25_app.bin"
            image.write_bytes(full[65536:])
            if image.read_bytes()!=full[65536:]: raise SystemExit("App checksum failed")
            print("Weather 2.x confirmed. Updating app only. Wi-Fi settings and log retained.")
        else:
            print("Full 2.5 installation. Saved Wi-Fi settings will be RESET.")
    else:
        if backup.stat().st_size!=16777216 or digest(backup)!=sha.read_text().strip():
            raise SystemExit("Backup checksum failed")
        image=backup
    if input("Replace current flash contents with "+image.name+"? Type YES: ").strip().upper()!="YES": raise SystemExit("Cancelled. Nothing written.")
    run("write_flash",offset,image)
    run("verify_flash",offset,image)
    print("Verified. Press RESET.")
if __name__=="__main__":
    main()
