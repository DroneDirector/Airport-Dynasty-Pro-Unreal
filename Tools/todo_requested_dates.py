"""Request date of every to-do item -> Tools/todo_requested.json ({no: 'YYYY-MM-DD'}).
First the date the owner's words carry in the item text ('owner, 2026-11-27', 'OWNER 2026-12-04'), else the earliest date
in the text, else the day the item first appeared in make_todo_pdf.py (git history). Rerun after adding items."""
import ast, json, os, re, subprocess
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(R, 'Tools', 'make_todo_pdf.py'); OUT = os.path.join(R, 'Tools', 'todo_requested.json')
old = json.load(open(OUT, encoding='utf-8')) if os.path.exists(OUT) else {}
rows = []
for n in ast.walk(ast.parse(open(SRC, encoding='utf-8').read())):
    if isinstance(n, ast.Tuple) and len(n.elts) == 6 and isinstance(n.elts[0], ast.Constant) and str(n.elts[0].value).isdigit():
        try: rows.append(tuple(ast.literal_eval(e) for e in n.elts))
        except Exception: pass
def first_commit(no):
    o = subprocess.run(['git', '-C', R, 'log', '--reverse', '--format=%ad', '--date=short', '-S', "('%s'," % no, '--', 'Tools/make_todo_pdf.py'],
                       capture_output=True, text=True).stdout.split()
    return o[0] if o else ''
res = {}
for no, text, *_ in rows:
    if no in old: res[no] = old[no]; continue
    m = re.search(r'owner[,:]?\s*(20\d\d-\d\d-\d\d)', text, re.I) or re.search(r'(20\d\d-\d\d-\d\d)', text)
    g = first_commit(no)
    d = m.group(1) if m else g
    if m and g and g < d: d = g   # (a later date in the text is a progress note: the item was on the list before)
    res[no] = d
json.dump(res, open(OUT, 'w', encoding='utf-8'), indent=0, sort_keys=True)
print(len(res), 'dates;', sum(1 for v in res.values() if not v), 'unknown')
