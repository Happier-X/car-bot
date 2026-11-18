"""Validate the local build and freeze its app image without touching hardware."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parent
IDF = Path('C:/esp/v6.1/esp-idf')
CAR = Path('C:/esp/xiaozhi-esp32')
ROLLBACK = Path('C:/esp/touch-check-20261117-02')
APP_NAME = 'car_robot_wifi_diag.bin'


def fingerprint(path):
    data = path.read_bytes()
    return {'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()}


def run_local_check(*args):
    return subprocess.check_output([sys.executable, '-I', *args], encoding='utf-8', errors='replace')


def read_config(path):
    return dict(line.split('=', 1) for line in path.read_text(encoding='utf-8').splitlines()
                if line.startswith('CONFIG_') and '=' in line)


def main():
    build = ROOT / 'build'
    assert 'CHILD_EXIT_CODE=0' in (ROOT / 'build-receipt.log').read_text(encoding='utf-8-sig')
    assert 'Project build complete' in (ROOT / 'build-stdout.log').read_text(encoding='utf-8-sig')
    config = read_config(ROOT / 'sdkconfig')
    car_config = read_config(CAR / 'sdkconfig')
    matching_options = (
        'IDF_TARGET ESPTOOLPY_FLASHMODE ESPTOOLPY_FLASHFREQ ESPTOOLPY_FLASHSIZE '
        'ESP_DEFAULT_CPU_FREQ_MHZ SPIRAM SPIRAM_MODE_OCT SPIRAM_SPEED '
        'SPIRAM_MALLOC_ALWAYSINTERNAL SPIRAM_MALLOC_RESERVE_INTERNAL '
        'ESP_BROWNOUT_DET ESP_BROWNOUT_DET_LVL ESP_BROWNOUT_USE_INTR '
        'ESP_PHY_CALIBRATION_AND_DATA_STORAGE ESP_PHY_CALIBRATION_MODE '
        'ESP_PHY_MAX_WIFI_TX_POWER ESP_PHY_MAX_TX_POWER ESP_CONSOLE_UART_NUM '
        'ESP_CONSOLE_UART_BAUDRATE ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG'
    ).split()
    matching_options = ['CONFIG_' + option for option in matching_options]
    assert all(config[option] == car_config[option] for option in matching_options)
    assert 'CONFIG_ESP_WIFI_NVS_ENABLED' not in config
    assert '#define CAR_ROBOT_ENABLE_WIFI 0' in (CAR / 'main/boards/car-robot/config.h').read_text(encoding='utf-8')

    app = build / APP_NAME
    image_info = run_local_check('-m', 'esptool', '--chip', 'esp32s3', 'image-info', str(app))
    print(image_info)
    assert 'ESP32-S3' in image_info
    assert 'Checksum:' in image_info and 'Validation hash:' in image_info
    assert '(invalid)' not in image_info.lower() and image_info.lower().count('(valid)') >= 2
    assert all(label in image_info for label in ('DIO', '80m', '16MB'))

    table = build / 'partition_table/partition-table.bin'
    partition_info = run_local_check(str(IDF / 'components/partition_table/gen_esp32part.py'), str(table))
    parts = {fields[0]: fields[3:5] for line in partition_info.splitlines()
             if not line.startswith('#') and len(fields := line.split(',')) >= 5}
    assert parts['ota_0'][0] == '0x20000' and parts['ota_1'][0] == '0x410000'
    for name, size in (('ota_0', '4032K'), ('ota_1', '4032K')):
        assert parts[name][1].lower() in (size.lower(), '0x3f0000')
    assert app.stat().st_size <= 0x3f0000
    assert (ROOT / '16m.csv').read_bytes() == (CAR / 'partitions/v2/16m.csv').read_bytes()
    car_table = CAR / 'build/partition_table/partition-table.bin'
    assert fingerprint(table) == fingerprint(car_table)
    flash_metadata = json.loads((build / 'flasher_args.json').read_text(encoding='utf-8'))
    assert flash_metadata['app']['offset'] == '0x20000'
    assert flash_metadata['flash_settings'] == {'flash_mode': 'dio', 'flash_size': '16MB', 'flash_freq': '80m'}

    rollback_manifest = json.loads((ROLLBACK / 'manifest.json').read_text(encoding='utf-8-sig'))
    rollback_entry = next(entry for entry in rollback_manifest if entry['name'] == 'xiaozhi.bin')
    rollback_actual = fingerprint(ROLLBACK / 'xiaozhi.bin')
    assert rollback_actual == {key: rollback_entry[key] for key in ('bytes', 'sha256')}

    release = ROOT / 'release-01'
    release.mkdir(exist_ok=False)
    shutil.copyfile(app, release / APP_NAME)
    assert fingerprint(release / APP_NAME) == fingerprint(app)
    (release / 'image-info.log').write_text(image_info, encoding='utf-8')
    (release / 'partition-info.csv').write_text(partition_info, encoding='utf-8')
    receipt = {
        'id': 'CAR_WIFI_DIAG_01',
        'chip': 'esp32s3',
        'app': {'name': APP_NAME, **fingerprint(app)},
        'build_child_exit_code': 0,
        'build_stderr_bytes': (ROOT / 'build-stderr.log').stat().st_size,
        'matching_production_config': matching_options,
        'partitions': parts,
        'partition_table': fingerprint(table),
        'matches_production_partition_table': True,
        'build_app_offset': flash_metadata['app']['offset'],
        'hardware_tested': False,
        'rollback_image': {'path': str(ROLLBACK / 'xiaozhi.bin'), **rollback_actual},
    }
    manifest = json.dumps(receipt, indent=2) + '\n'
    (release / 'manifest.json').write_text(manifest, encoding='utf-8')
    print(manifest)


if __name__ == '__main__':
    main()
