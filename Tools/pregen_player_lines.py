"""The second pre-made pass (owner 12-01: talking to anyone is instant): every sentence of Tools/voice_lines_player.txt
(Tools/make_player_lines.py) in the voices that can say it (owner 12-01: its speakers' roles from
make_player_lines.player_roles() -> Tools/voice_roles.py; a sentence not found there: every voice), into the same
library as the first pass (F:/ADP-VoicePremade/<voice>/<key>.ogg, the key and sentence split of Chatterbox.cpp - taken
from Tools/pregen_npc_lines.py). Stop at any moment and start again: finished files are skipped, each file is written
to <name>.tmp and renamed only when whole. It waits for nothing: it refuses to start while the first pass has not
logged "finished:" (both at once would halve each), unless --force.

  python Tools/pregen_player_lines.py [--estimate] [--force] [--threads 4] [--voices a,b] [--all-voices] [--spread N]
                                      [--gpu [--lm fp16|q4]]      (--gpu: as in pregen_npc_lines.py)
"""
import argparse, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pregen_npc_lines as p1

LIST = os.path.join(HERE, 'voice_lines_player.txt')


def first_pass_finished():
    if not os.path.exists(p1.LOG):
        return True
    last_start, last_end = '', ''
    for ln in open(p1.LOG, encoding='utf-8', errors='replace'):
        if ' start: ' in ln and 'pass 2' not in ln: last_start = ln
        if ' finished: ' in ln and 'pass 2' not in ln: last_end = ln
    return bool(last_end) and last_end[:19] >= last_start[:19]


def main():
    ap = argparse.ArgumentParser()
    p1.add_common_args(ap)
    ap.add_argument('--force', action='store_true')
    a = ap.parse_args()
    if a.gpu and not a.estimate and (a.force or first_pass_finished()):
        rc = p1.relaunch_on_gpu_python()
        if rc is not None:
            sys.exit(rc)
    sents = [s for s in (ln.strip() for ln in open(LIST, encoding='utf-8')) if s]
    try:
        import make_player_lines
        roles = make_player_lines.player_roles()
    except Exception as e:
        print('roles not read - every voice:', repr(e)); roles = {}
    voices, jobs = p1.plan(a, [(sn, frozenset(roles.get(sn, ()))) for sn in sents])
    secs = sum(len(sn) for sn, _ in jobs) / 14.0
    have = p1.existing(a.out, jobs)
    untagged = sum(1 for sn in sents if sn not in roles)
    print(f'{len(sents)} sentences ({untagged} without roles: every voice), {len(jobs)} files in the voices that say them '
          f'(every voice: {len(sents) * len(voices)}), {have} already made, {len(jobs) - have} to make, ~{secs / 3600:.1f} h of speech')
    if a.estimate:
        return
    if not a.force and not first_pass_finished():
        print('the first pass (pregen_npc_lines.py) has not finished - not started (--force to run anyway)')
        return
    p1.run_jobs(a, jobs, 'pass 2 ')


if __name__ == '__main__':
    main()
