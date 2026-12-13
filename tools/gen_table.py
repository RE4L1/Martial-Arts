"""Regenerates src/achievements_table.h from tools/achievements.json.

Edit names, descriptions or grades (bronze/silver/gold) in the JSON, then run:
    python tools/gen_table.py
and rebuild with build.bat.
"""
import json, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
A = json.load(open(os.path.join(ROOT, 'tools', 'achievements.json'), encoding='utf-8'))
esc = lambda s: s.replace('\\', '\\\\').replace('"', '\\"')
out = ['/* Generated from tools/achievements.json - do not edit by hand. */',
       '/* Ids and codes match TdGame/Config/DefaultAchievements.ini ([Tp.TpAchievementManager] AchievementBindings). */',
       'typedef struct { int id; const char *code; const wchar_t *name; const wchar_t *desc; char grade; } MeAchievement;',
       '#define ME_ACH_COUNT %d' % len(A), 'static const MeAchievement ME_ACH[ME_ACH_COUNT] = {']
for a in A:
    out.append('    { %2d, "%s", L"%s", L"%s", \'%s\' },' % (a['id'], a['code'], esc(a['name']), esc(a['desc']), a['grade'][0]))
out.append('};')
open(os.path.join(ROOT, 'src', 'achievements_table.h'), 'w', encoding='utf-8').write('\n'.join(out) + '\n')
print('wrote src/achievements_table.h with', len(A), 'achievements')
