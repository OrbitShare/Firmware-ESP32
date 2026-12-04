"""Puts a partner's name on a board's screen over its serial cable.

    python3 tools/set_name.py /dev/cu.usbserial-XXXX "ครัวยายแก้ว"
    python3 tools/set_name.py /dev/cu.usbserial-XXXX "บรรทัดแรก|บรรทัดสอง"
    python3 tools/set_name.py /dev/cu.usbserial-XXXX --clear

The name belongs to the board's current kind (shop or car) and code: set those
first. macOS only (the Thai text is drawn by macOS). Needs pyserial, Pillow.
"""
import sys
import time

import serial

from name_mask import mask


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    port, name = sys.argv[1], sys.argv[2]
    data = None if name == '--clear' else mask(name)
    with serial.Serial(port, 115200, timeout=3) as s:
        time.sleep(3)  # opening the port restarts the board
        s.reset_input_buffer()

        def send(line):
            s.write((line + '\n').encode())
            while True:
                reply = s.readline().decode('utf-8', 'replace').strip()
                if not reply:
                    sys.exit(f'no answer to: {line[:20]} (old firmware?)')
                if reply.startswith('error'):
                    sys.exit(reply)
                if reply == 'ok':
                    return

        if data is None:
            send('name clear')
        else:
            send('name begin')
            for i in range(0, len(data), 60):
                send('name data ' + data[i:i + 60].hex())
            send('name end')
    print('done')


if __name__ == '__main__':
    main()
