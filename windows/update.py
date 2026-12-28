"""Windows bench installer. Run only on an unencrypted NM-EPD-420 v1.0 without LoRa."""
import sys, subprocess, time, hashlib, re
from pathlib import Path
from serial.tools.list_ports import comports
from serial import Serial

root=Path(__file__).resolve().parent
known=[(1428880, '9856f43c1552e903867dec146f4db1d50cdec6b626e98dcbf7af907c07ccfd3c'), (1457472, '100e273f80d1c80c079c23f9f8a856eeeb6a43843318e1f58f3b34527dafc4bb'), (1508800, 'ad26642c070efa1c423f189b15b0798d752f76080debe942d49c280b1ea7f200'), (1511120, '4c2f79fcfa2b1e96319ca9f81914db042847fe6b239432bbe5ce809a59b7394b'), (1402576, '8f200d12bd71f398dd34bfdc5fb86f9eee38aeb5671e9ef4f5cb72bb4ab83175')]
def main():
    print("Weather 2.5 | APP UPDATE ONLY | Enter port to install immediately")
    for p in comports():
        print(p.device, p.description)
    port=input("COM port (for example COM5): ").strip().upper()
    if not re.fullmatch(r"COM[0-9]+",port):
        raise SystemExit("Invalid port")

    def run(*args):
        result=subprocess.run([sys.executable,"-m","esptool","--chip","esp32s3","--port",port,
                              "--baud","460800","--after","no_reset" if args[0] != "verify_flash" or args[1]=="0x8000" else "hard_reset",*map(str,args)],stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT,text=True,errors="replace")
        print(result.stdout[-900:])
        if result.returncode:
            raise SystemExit("Stopped. Check port, BOOT/RESET and cable.")
        time.sleep(2)
        return result.stdout
    from tempfile import TemporaryDirectory
    full=(root/'NM420_Weather_25_full.bin').read_bytes()
    if hashlib.sha256(full).hexdigest()!='b7d595056651f61756ca1c48a4368b077d0512085fdb16b7f90349212c8e7a76':
        raise SystemExit('Invalid firmware. Nothing written.')
    info=run('flash_id')
    match=re.search(r'MAC:\s*([0-9a-f:]{17})',info,re.I)
    if not match or not re.search(r'Detected flash size:\s*16MB',info,re.I):
        raise SystemExit('Unknown board. Nothing written.')
    mac=match.group(1).lower()
    folder=Path.home()/'NM420-v2-backups'/mac.replace(':','')
    for backup in sorted(folder.glob('*/original.bin'),reverse=True)+[folder/'original.bin']:
        sha=backup.with_suffix('.sha256')
        if not sha.is_file() or not backup.is_file() or backup.stat().st_size!=16777216: continue
        data=backup.read_bytes()
        if hashlib.sha256(data).hexdigest()!=sha.read_text().strip(): continue
        if data[32768:35840]!=full[32768:35840] or data[57344:65536]!=full[57344:65536]: continue
        end=next((n for n,h in known if hashlib.sha256(data[65536:n]).hexdigest()==h),None)
        if end: break
    else:
        raise SystemExit('No verified Weather backup for this MAC. Nothing written.')
    print('Using saved backup:',backup)
    with TemporaryDirectory() as tmp:
        checks=[]
        for start,stop in [(32768,35840),(57344,65536),(65536,end)]:
            path=Path(tmp)/('%x.bin'%start)
            path.write_bytes(data[start:stop])
            checks.extend([hex(start),path])
        run('verify_flash',*checks)
        app=Path(tmp)/'Weather25_app.bin'
        app.write_bytes(full[65536:])
        print('Installing 2.5 at 0x10000. Keep USB connected.',flush=True)
        run('write_flash','0x10000',app)
        run('verify_flash','0x10000',app)
        print('Weather 2.5 verified. Release BOOT and press RESET.')
if __name__=='__main__':
    main()
