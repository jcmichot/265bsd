"""Extract GNU Readline editing primitives and Bash job specifications."""
from pathlib import Path
import tarfile, hashlib, re

archive = Path('contrib/bash-2.05b.tar.gz')
if hashlib.sha256(archive.read_bytes()).hexdigest() != 'ba03d412998cc54bd0b0f2d6c32100967d3137098affdc2d32e6e7c11b163fe4':
    raise ValueError('unexpected GNU sources')
with tarfile.open(archive) as tar:
    def read(name):
        return tar.extractfile('bash-2.05b/'+name).read().decode('latin1')
    text = read('lib/readline/text.c')
    common = read('builtins/common.c')
    jobs = read('jobs.c')

def body(source, name):
    return source.split('\n'+name+' (',1)[1].split('\n{',1)[1].split('\n}',1)[0]

# The target has a fixed input buffer and one snapshot instead of an undo list.
ins = body(text, 'rl_insert_text').replace('rl_line_buffer_len','156')
ins = ins.replace('rl_extend_line_buffer (rl_end + l);','return 0;')
ins = ins.split('/* Remember')[0] + 'rl_point += l;' + ins.split('rl_point += l;')[1]
delete = body(text,'rl_delete_text').replace('register char *text;', 'int tmp;')
delete = delete.replace('SWAP (from, to);','{ tmp=from; from=to; to=tmp; }')
delete = delete.replace('text = rl_copy_text (from, to);','')
delete = delete.split('/* Remember')[0] + 'rl_end -= diff;' + delete.split('rl_end -= diff;')[1]
with Path('out/rl205.inc').open('w') as f:
    for sig,code in [('rl_insert_text(const char *string)',ins),
                     ('rl_delete_text(int from,int to)',delete)] + [
                     (key+'(void)',body(text,key)) for key in ('rl_beg_of_line','rl_end_of_line')]:
        f.write('static int '+sig+'{'+code+'\n}\n')
spec = body(common,'get_job_spec').split('word = list->word->word;')[1]
Path('out/spec205.inc').write_text('static int get_job_spec(char *word){ int job,jflags;'+spec+'\n}\n')

# The group snapshot is immutable during resolution. No SIGCHLD mask needed.
with Path('out/jobs205.inc').open('w') as f:
    for name,args in [('most_recent_job_in_state','int job,int wanted'),
                      ('job_last_stopped','int job'),('job_last_running','int job'),
                      ('set_current_job','int job'),('reset_current','void')]:
        code=body(jobs,name)
        if name=='most_recent_job_in_state':
            code=re.sub(r'^.*(?:sigset_t|BLOCK_CHILD).*$', '', code, flags=re.M)
            code=code.replace('== state','== wanted')
        kind='void' if name in ('set_current_job','reset_current') else 'int'
        f.write(f'static {kind} {name}({args}){{{code}\n}}\n')

with Path('out/word205.inc').open('w') as f:
    for name in ('rl_forward_word','rl_backward_word'):
        f.write('static int '+name+'(int count,int key){'+body(text,name)+'\n}\n')
