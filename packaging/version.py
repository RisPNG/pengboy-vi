import argparse
import re
from pathlib import Path

parts = ('major', 'minor', 'patch')
parser = argparse.ArgumentParser(description='Read or bump the Peng Boy release version.')
parser.add_argument('--bump', choices=parts)
parser.add_argument('--dry-run', action='store_true')
args = parser.parse_args()

project = Path(__file__).resolve().parents[1] / 'CMakeLists.txt'
source = project.read_text(encoding='utf-8')
match = re.search(r'\bproject\(\s*PengBoy\s+VERSION\s+(\d+\.\d+\.\d+)\b', source)
if not match:
    parser.error('Expected a three-part project version in CMakeLists.txt.')

version = match[1]
if args.bump:
    numbers = [int(value) for value in version.split('.')]
    index = parts.index(args.bump)
    numbers[index] += 1
    numbers[index + 1:] = [0] * (len(parts) - index - 1)
    version = '.'.join(map(str, numbers))
    if not args.dry_run:
        project.write_text(source[:match.start(1)] + version + source[match.end(1):], encoding='utf-8', newline='\n')
print(version)
