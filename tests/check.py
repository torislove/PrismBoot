from pathlib import Path
import re,subprocess
root=Path(__file__).resolve().parents[1]
for doc in root.rglob('*.md'):
    for href in re.findall(r'\]\(([^)]+)\)',doc.read_text()):
        if '://' not in href:
            assert (doc.parent/href.split('#')[0]).exists(),href
html=(root/'index.html').read_text()
js=html.split('<script>')[1].split('</script>')[0]
assert not any(t in js for t in ['fetch(', 'XMLHttpRequest','localStorage','WebSocket','location.href'])
subprocess.run(['node','--check'],input=js,text=True,check=True)
subprocess.run(['node',str(root/'tests/demo.cjs')],cwd=root,check=True)
print('Local documentation links and simulation checks passed.')
