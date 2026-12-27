import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import health
import prism_core as pc

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    env = root / 'env'
    assert 'unavailable' in health.boot_status(env)
    for n in range(4):
        env.write_text(f'prism_os=windows\nprism_left={n}\n')
        assert ('Normal' if not n else f'{n} GRUB') in health.boot_status(env)
    env.write_text('recordfail=1\nprism_left=3\nprism_os=windows')
    assert 'Recovery' in health.boot_status(env)
    env.write_text('prism_skip_once=1\n')
    assert 'Direct' in health.boot_status(env)
    env.write_text('prism_os=linux\nprism_left=2\n')
    assert 'Linux · 2 GRUB' in health.boot_status(env)

    assert 'No Linux' in health.updates(root)
    (root / 'run').mkdir()
    (root / 'run/reboot-required').touch()
    assert 'requests' in health.updates(root)
    (root / 'system-update').symlink_to('offline')
    assert 'scheduled' in health.updates(root)

    # Theme & direct status helpers
    assert 'Standard' in health.theme_status(root / 'theme', root / 'opt.cfg')
    (root / 'theme').mkdir()
    (root / 'theme/theme.txt').write_text('title-text: ""\n')
    (root / 'opt.cfg').write_text('# PrismBoot theme v1\n')
    assert 'active' in health.theme_status(root / 'theme', root / 'opt.cfg')
    assert 'Standard' in health.direct_status(root / 'd.cfg', root / 'hook')
    (root / 'hook').write_text('trial')
    assert 'skip hook' in health.direct_status(root / 'd.cfg', root / 'hook')

    # Update session status from ESP state.bin
    st = pc.BootState(
        flags=pc.FLAG_ACTIVE,
        os_kind=pc.OS_WINDOWS,
        attempts_left=2,
        attempts_done=1,
        generation=2,
        loader_path=r'\EFI\Microsoft\Boot\bootmgfw.efi',
    )
    pc.atomic_write_state(root / 'EFI/PrismBoot/state.bin', st)
    sess = health.update_session_status(root)
    assert sess['source'] == 'primary' and '2 auto-boots left' in sess['summary']

    # Sanitized report omits internal IDs/secrets
    san = health.sanitize_report({'entries': [{'id': '0004', 'label': 'Ubuntu', 'active': True, 'verified': True}], 'session': sess})
    assert 'id' not in san['entries'][0]

print('Boot and update status tests passed')
