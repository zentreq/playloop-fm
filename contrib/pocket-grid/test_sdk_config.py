"""Check initialization against the patched source compiled by the target build."""
from pathlib import Path
import sys
root=Path(sys.argv[1])
s=(root/"firmware/ble/ble_central.c").read_text()
init=s.split("void ble_profile_init(void)\n{",1)[1].split("\n}",1)[0]
assert "ble_stack_gatt_role(2);" in init
assert "gatt_client_init();" in init
assert "gatt_client_register_packet_handler(cbk_packet_handler);" in init
assert "att_server_init(BLE_GATT_DB, att_read_cb, att_write_cb);" in init
assert "att_server_register_packet_handler(cbk_packet_handler);" in init
assert 'set_err("GATT TIMEOUT",wg_gatt_results);' in s
assert "++wg_gatt_results;" in s
print("PASS: SDK central resource allocation and matching GATT initialization")
