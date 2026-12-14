# Derived boot2 code: Raspberry Pi Pico SDK, BSD-3-Clause.
from pathlib import Path
import subprocess,sys,tempfile,re,struct,binascii,hashlib,json
qmk=Path(sys.argv[1]).resolve();arm=Path(sys.argv[2]).resolve();target=Path(__file__).resolve().parents[1]
sdk=qmk/'lib/pico-sdk';src=sdk/'src/rp2_common/boot_stage2/boot2_w25q080.S'
def crc(data):
 rev=lambda x,n:int(f'{x:0{n}b}'[::-1],2)
 return rev((binascii.crc32(bytes(rev(b,8) for b in data),0)^0xffffffff)&0xffffffff,32)
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True)
 if r.returncode:raise RuntimeError(r.stderr.decode(errors='replace'))
with tempfile.TemporaryDirectory() as td:
 t=Path(td);(t/'pico.h').write_text('// No C configuration required by this assembly.\n')
 def build(div,slow):
  s=src.read_text()
  if slow:s=s.replace('(2 << PADS_QSPI_GPIO_QSPI_SCLK_DRIVE_LSB | PADS_QSPI_GPIO_QSPI_SCLK_SLEWFAST_BITS)','(1 << PADS_QSPI_GPIO_QSPI_SCLK_DRIVE_LSB)')
  (t/'boot.S').write_text(s)
  run([arm/'arm-none-eabi-gcc.exe','-mcpu=cortex-m0plus','-mthumb','-x','assembler-with-cpp','-c',f'-DPICO_FLASH_SPI_CLKDIV={div}','-I'+str(t),'-I'+str(src.parent/'asminclude'),'-I'+str(sdk/'src/rp2_common/pico_platform/include'),'-I'+str(sdk/'src/rp2040/hardware_regs/include'),t/'boot.S','-o',t/'boot.o'])
  run([arm/'arm-none-eabi-ld.exe','-T',src.parent/'boot_stage2.ld',t/'boot.o','-o',t/'boot.elf'])
  run([arm/'arm-none-eabi-objcopy.exe','-O','binary',t/'boot.elf',t/'boot.bin'])
  d=(t/'boot.bin').read_bytes();assert len(d)<=252;d=d+bytes(252-len(d));return d+struct.pack('<I',crc(d))
 original=(qmk/'platforms/chibios/vendors/RP/stage2_bootloaders.c').read_text().rsplit('#else',1)[1]
 baseline=bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',original));stock=build(4,False)
 assert stock==baseline,'SDK-generated stock boot2 differs from pinned QMK; stop and review'
 data=build(8,True)
 lines=['// Copyright (c) 2019-2021 Raspberry Pi (Trading) Ltd.','// SPDX-License-Identifier: BSD-3-Clause','// Generated from pinned Pico SDK boot2_w25q080.S. CLKDIV=8; SCLK=4mA, slow slew.','#include <stdint.h>','const uint8_t __attribute__((used,section(".primeball_boot2"))) primeball_boot2[256] = {']
 lines += ['    '+', '.join(f'0x{x:02x}' for x in data[i:i+16])+',' for i in range(0,256,16)];lines+=['};','extern const uint8_t __wrap_BOOT2_ROM[256] __attribute__((alias("primeball_boot2")));']
 (target/'primeball_boot2.c').write_text('\n'.join(lines)+'\n')
 print(json.dumps({'stock_matches_pinned_QMK':True,'clock_divider':8,'clock_drive_mA':4,'clock_slew':'slow','boot2_bytes':len(data),'CRC':hex(crc(data[:252])),'SHA256':hashlib.sha256(data).hexdigest()}))
