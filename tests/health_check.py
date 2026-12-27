import tempfile,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import health
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    env=root/'env'
    assert 'unavailable' in health.boot_status(env)
    for n in range(4):
        env.write_text(f'prism_os=windows\nprism_left={n}\n')
        assert ('Normal' if not n else f'{n} GRUB') in health.boot_status(env)
    env.write_text('recordfail=1\nprism_left=3\nprism_os=windows')
    assert 'Recovery' in health.boot_status(env)
    assert 'No Ubuntu' in health.updates(root)
    (root/'run').mkdir()
    (root/'run/reboot-required').touch()
    assert 'requests' in health.updates(root)
    (root/'system-update').symlink_to('offline')
    assert 'scheduled' in health.updates(root)
print('Boot and update status tests passed')
