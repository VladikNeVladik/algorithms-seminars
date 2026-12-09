#!/usr/bin/python3
import subprocess
import re
import os
import yaml

RUNNING_CONFIG = "bluetooth-devices.yaml"

scan_cmd = ["btmgmt", "find"]
scan_rslt = subprocess.run(scan_cmd, capture_output=True, text=True, check=True)
scan_rslt_str = str(scan_rslt.stdout)

REGEX_RSSI = re.compile(r"^hci0 dev_found: (?P<device>([\dA-F:]+)) type .* rssi (?P<rssi>([-\d]+)) flags .*", re.MULTILINE)

if os.path.exists(RUNNING_CONFIG):
	with open(RUNNING_CONFIG, "r") as file:
		data = yaml.load(file, Loader=yaml.CSafeLoader)

		devices = {}
		for item in data:
			device = item['device']
			rssi = item['rssi']
			devices[device] = {'rssi': rssi}
else:
	devices = {}

for line in scan_rslt_str.split('\n'):
	match = REGEX_RSSI.match(line)
	if match:
		device = match.group("device")
		rssi = match.group("rssi")

		devices[device] = {'rssi': int(rssi)}

devices = sorted(devices.items(), key=lambda item: (-item[1]['rssi']))

RESET = "\033[0m"
RED = "\033[1;31m"
GREEN = "\033[1;32m"
YELLOW = "\033[1;33m"
WHITE = "\033[0;37m"

device_data = []
for device, specs in devices:
	rssi = specs['rssi']

	if rssi >= -50:
		color = GREEN
	elif rssi >= -67:
		color = YELLOW
	elif rssi >= -75:
		color = RED
	else:
		color = WHITE

	distance = 10**((-55-rssi)/30)

	print(f"{color}DEVICE {device} DISTANCE {distance:4.1f}m{RESET}")
	device_data.append({'device': device, 'rssi': rssi})

with open(RUNNING_CONFIG, "w") as file:
	yaml.dump(device_data, file)