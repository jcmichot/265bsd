"""Use the GNU sparse list implementation with a bounded 65C02 arena."""
from pathlib import Path
import tarfile

# grammar205.py has already checked the complete archive digest.
with tarfile.open('contrib/bash-2.05b.tar.gz') as tar:
    def get(file):
        return tar.extractfile('bash-2.05b/'+file).read().decode('latin1')
    header,source=get('array.h'),get('array.c')
def section(s,start,stop):
    return s[s.index(start):s.index(stop,s.index(start))]

with Path('out/arrays205.inc').open('w') as out:
    print(source.split('#include')[0], file=out)
    print('typedef int arrayind_t;',file=out)
    print(section(header,'enum atype','typedef int sh_ae'),file=out)
    print(section(header,'#define array_num_elements','#define ALL_ELEMENT_SUB'),file=out)
    print(section(source,'#define ADD_BEFORE','static char *array_to_string_internal'),file=out)
    print('''/* Borrow strings for one parse. A shell binding owns each value. */
static ARRAY_ELEMENT arena[25];
static u8 available;
static ARRAY_ELEMENT *array_create_element(int i,char *s){
    ARRAY_ELEMENT *item=arena+available++;
    item->ind=i;
    item->value=s;
    return item;
}''',file=out)
    for name,args in [('array_insert','ARRAY *a,int i,char *v'),('array_reference','ARRAY *a,int i')]:
        body=source.split('\n'+name+'(',1)[1].split('\n{',1)[1].split('\n}',1)[0]
        body=body.replace('array_dispose_element(new);','available--;').replace('free(element_value(ae));','').replace('savestring(v)','v')
        result='int' if name=='array_insert' else 'char *'
        print(f'static {result} {name}({args}){{'+body+'\n}', file=out)

# Reuse GNU match ordering and substitution. Replace the unbounded output
# allocator and check both the copy loop and the final remainder.
with tarfile.open('contrib/bash-2.05b.tar.gz') as tar:
    subst=tar.extractfile('bash-2.05b/subst.c').read().decode('latin1')
def body(name):
    return subst.split('\n'+name+' (',1)[1].split('\n{',1)[1].split('\n}',1)[0]
match=body('match_pattern').replace('STRLEN','strlen').replace('register ','')
match=match.replace('strmatch (pat, p, FNMATCH_EXTFLAG) == 0','globMatch(pat,p)')
match=match.replace('strmatch (pat, string, FNMATCH_EXTFLAG) == 0','globMatch(pat,string)')
replace=body('pat_subst').replace('STRLEN','strlen')
replace=replace.replace('ret = (char *)xmalloc (replen + l + 2);','if(replen+l>154)return 0; ret=replacement;')
replace=replace.replace('ret = (char *)xmalloc (rsize = 64);','ret=replacement;')
replace=replace.replace('int rsize, rptr','int rptr')
replace=replace.replace('RESIZE_MALLOCED_BUFFER (ret, rptr, (l + replen), rsize, 64);','if(rptr+l+replen>154)return 0;')
replace=replace.replace('RESIZE_MALLOCED_BUFFER (ret, rptr, strlen(str) + 1, rsize, 64);','if(rptr+strlen(str)>154)return 0;')
replace=replace.replace('if (s == e)','if (s == e && *e)')
with Path('out/sub205.inc').open('w') as out:
    print(subst.split('#include',1)[0].split('#if')[0], file=out)
    print('static int match_pattern(char *string,char *pat,int mtype,char **sp,char **ep){',match,'}',file=out)
    print('static char *pat_subst(char *string,char *pat,char *rep,int mflags){',replace,'}',file=out)
