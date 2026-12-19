"""Construit les pages texte ASCII pour la ROM 80 colonnes."""
from pathlib import Path
import html, re, textwrap, unicodedata
from collections import defaultdict
from aout import DEMOS
doc=Path("manual.md").read_text()
pages=defaultdict(list)
commands=({p.name for p in Path("out/bin").iterdir()}-{"prodos"})|set(DEMOS)|{"man","less"}
for line in (doc.split("### Diagnostics")[0]+doc[doc.index("## Fichiers et parcours"):]).splitlines():
    if not line.startswith("| `"): continue
    call,desc=line.strip("|").split("|",1)
    names=set()
    for example in re.findall(r"`([^`]+)`",call):
        name=example.split()[0].split("/")[-1]
        if re.fullmatch("[a-z][a-z0-9]{0,11}",name): names.add(name)
    for name in names:
        pages[name].append(call.strip()+"\n"+desc.strip())
def section(start,end):
    return doc.split(start,1)[1].split(end,1)[0].strip()
pages["vi"].append("Dans vi,"+section("Dans **vi**,","Dans **ed**"))
pages["ed"].append("Dans ed,"+section("Dans **ed**,","## Tâches"))
pages["sh"].append(section("### Tubes de processus en 0.11.6","### Diagnostics"))
pages["od"].append("Pour od et hd,"+section("Pour od et hd,","### Options de dd"))
pages["hd"].append(pages["od"][-1])
pages["find"].append(section("### find","## Texte"))
pages["dd"].append(section("### Options de dd","Exemples pour"))
pages["make"].append(section("### Syntaxe de make","### Sous-ensemble"))
pages["c4"].append(section("### Sous-ensemble de C","## Bourne"))
pages["v7lib"].append("time(ptr) returns seconds or -1 without an RTC. alarm accepts 0..254 seconds. sleep returns remaining seconds. Timed waits and alarms require a running timer.")
pages["alias"]=["Bash: alias [name=word], unalias name. Five entries including l and lf. Interactive sh uses fixed shortcuts. ls has no alias."]
for shell in ("sh","bash"):
    pages.setdefault(shell,[]).append("TAB complete la commande ou le chemin. Ctrl-O et Ctrl-K coupent le suffixe. Sur Apple II, Ctrl-K en fin de ligne equivaut a Haut. Ctrl-P/N rappelle toujours les commandes.")
pages["man"]=["man [1] commande\nman /bin/ls\nman ou man -k\nAffiche le manuel ou son index. Espace avance d'une page, Entree d'une ligne, q quitte. Les pages sont dans /usr/man/man1."]
pages["mount"].append("""Disk II (ProDOS 140 Kio, 16 secteurs, lecture seule)
ls -la /dev
mkdir /prodos
mount -t prodos /dev/fds6d2 /prodos
df -h
umount /prodos
fds6d2 designe le lecteur 2 du slot 6. Deux noms par controleur detecte, meme sans disquette. Pour SmartPort, utiliser /dev/hd2.
16 volumes secondaires V7 ou ProDOS. V7 rw avec -o rw sur support inscriptible (1016 inodes maximum). Quitter son repertoire et le demonter avant de changer de support.""")
pages["umount"].append("Exemple : cd / puis umount /prodos. Voir man mount.")
pages["prodos"]=["Voir man mount. Exemple : mount -t prodos /dev/fds6d2 /pro"]
pages["df"]=["df [-hi] [path ...]\nReport each selected filesystem once. Files and directories may be relative. -h uses binary units. -i includes inodes. AUX appears last for an unfiltered list or temporary storage. Example: df -hi / /home"]
pages["uname"]=["uname [-amnrsv]\n-s system (default), -n hostname, -r release, -v kernel version, -m machine, -a all five in that order. Flags may be combined."]
pages["hostname"]=["hostname | hostname -s | hostname name\nRead /etc/hostname, show the short name or set a persistent name of up to 63 characters. Default: 265bsd.domain.tld."]
pages["dmesg"]=["dmesg\nAffiche /var/log/messages. ***BOOT*** repere chaque demarrage avec la date UTC et la version du noyau si une horloge est disponible.\ndmesg | more"]
pages['ping']=["ping adresse_IP\nTeste la connectivite ICMP du pilote CS8900A. Exemple : ping 192.168.65.1"]
pages["pccx"]=["Passe interne PCC pour etiquettes et tableaux locaux. Voir man pcc."]
pages["pccw"]=["Passe interne PCC pour les calculs sur 32 et 64 bits. Lancer pcc, voir man pcc."]
pages["pcc16"]=["Passe interne PCC. Indices 16 bits, pages de 512 octets sur RAMWorks puis V7."]
pages["pccg16"]=["Generateur 65C02 sur arbres pagines 16 bits. Appel interne par pcc."]
pages["pccpack"]=["Passe interne PCC. Prepare les fenetres du generateur 65C02. Voir man pcc."]
pages["fstab"]=["/etc/fstab : device directory type options dump pass",
    "Exemple : /dev/hd2 /pro prodos ro 0 0",
    "16 volumes secondaires maximum. Types prodos (ro ou rw), v7 (ro ou rw). noauto desactive le rappel. Le repertoire doit exister. Sans entree, mount -a reprend /etc/mtab, ecrit apres montage et efface par umount.",
    "tmpfs /tmp tmpfs rw,size=auto 0 0. Remplacer auto par 8k ou 256k pour plafonner la memoire commune au demarrage."]
pages["tmpfs"]=["/tmp et /ram partagent des pages de 512 octets. /tmp deborde sur V7. /ram refuse une page si le pool est plein. Les inodes et la reservation des blocs utilisent V7. Les fichiers sont effaces au prochain demarrage. df -h indique les pages occupees. Voir man fstab."]
pages["ramfs"]=pages["tmpfs"]
pages["mount"].append("16 volumes secondaires maximum. Un repertoire V7 distinct par volume. Inodes secondaires 1 a 1023. Voir man fstab et man tmpfs.")
pages['cards'].append('Phasor native uses VIA 1 at $Cn10. Mockingboard/Phasor means compatible mode at $Cn00. Timer 1 provides 128 Hz after IRQ verification. Do not change modes while the timer is active.')
for name in ('malloc','calloc','realloc','brk','sbrk'):
    pages[name].append('Include <stdlib.h> for malloc(n), calloc(count,size), realloc(ptr,n), free(ptr). Zero size returns NULL. Failed growth preserves ptr. Include <unistd.h> for brk(address) and sbrk(increment). Query with sbrk(0). Errors return -1 for break changes. Code and heap share 7424 bytes.')
for name in ('xmalloc','xread','xwrite','xfree','xram'):
    pages[name].append('Include <xmem.h>. xmalloc(low,high) returns a handle or 0. xmalloc(0,2) reserves 128 KiB. xread and xwrite take (handle,buffer,count,offsetLow,offsetHigh) and return bytes transferred or -1. Both words are required. xram(handle) counts RAM extents of 8192 bytes. Overflow uses disk swap. xfree(handle) releases storage. Handles are private to the process. Invalid handles and user buffers set EFAULT.')
pages['ps'].append('ps -m shows the heap span, sampled stack peak and storage for suspended tasks.')
pages['sysctl'].append('vm.heap and vm.stack report allocator and stack diagnostics. kern.textcheck compares resident code with disk on request. 0 equal, 1 mismatch, 2 read error.')
pages['systat'].append('systat -malloc -1 displays memory checks and counters once.')
pages['malloc'].append('Eight bytes per allocation plus alignment. Free marks only the first and last byte DD. Heap faults terminate with SIGABRT. Stack faults terminate with SIGSEGV. See /var/log/messages and sysctl vm.heap. Failed allocation sets ENOMEM.')
pages["mbtest"]=["mbtest [depth] - Test RAMWorks multi-bank programs. Requires eight AUX banks. Tests nested calls, fragmented data, invalid references, zero-fill and exhaustion. The depth option checks rejection of excessive recursion."]
pages["xmallocram"]=["Include <xmem.h>. xmallocram(low,high) returns a RAM-only process handle or zero. Use xread, xwrite, xram and xfree as for xmalloc. No disk extent is allocated."]
pages["head"]=["head [-N | -n N] [file] - Print the first N lines. Default 10."]
pages["tail"]=["tail [-N | -n N | +N] [file] - Print up to 10 final lines (511 bytes each), or stream from line N with +N (1..255)."]
pages["lex"]=['lex [-t] file.l - Generate lex.yy.c for PCC. -t writes to stdout. Remove old output first. Use cat file | scanner for standard input.', 'Definitions, literal strings, character classes, dot and greedy *, + and ? are available. The longest candidate wins, with ties in source order. No backtracking within a rule, groups, alternation or start conditions. Input is split at LF or 128 bytes. Up to 16 definitions, 24 rules and 2048 source bytes.', 'Example from /usr/src/lang: lex scan.l then cc -o scanner lex.yy.c then cat input | scanner.']
pages["yacc"]=['yacc [-d] file.y - Generate y.tab.c and optionally y.tab.h. Remove old outputs first. SLR(1) with integer values, %token, %start, %left, %right, %nonassoc and %prec. End each production group with a semicolon. Use final actions with $$ and $1 through $9. Supply yylex, yyerror and main.', 'Limits: 2048 source bytes, 15 terminals, 30 user symbols, 23 productions, 94 item positions, 39 states and 46 parser stack entries. Symbols must be at most 13 bytes. No error recovery, typed values or mid-rule actions.', 'Example from /usr/src/lang: lex math.l then yacc -d math.y then cc -o math y.tab.c then cat formula | math. Expected answer 14.']
pages["awk"]=["awk [-Fc] 'pattern { action }' [file ...] or awk [-Fc] -f script [file ...]. Use a pipe for stdin. Default separator is whitespace. -F sets one delimiter byte.", 'BEGIN, END, NR, NF, $0, $1 to $32, $NF, FS, OFS, length(), print, printf (%s and %d), next, exit, assignments, +=, -=, ++, integer arithmetic and comparisons. Patterns support /text/, ~, !~, V7 extended regular expressions. Use for (k in a) print k,a[k] to iterate keys.', 'Limits: 16 rules, 1024 script bytes, 383 bytes per record, 24 variables including array entries, 47 bytes per value, 16-bit integers. No floating point, nested control blocks.', 'Example: awk -f /usr/src/lang/bykey.awk /usr/src/lang/rows']
pages["join"]=["join [-a[12]] [-j[12] n] [-tc] [-e value] [-o 1.2 2.3 ...] file1 file2 - Merge two sorted inputs. File2 must be seekable. Maximum 20 fields and 383 bytes per line."]
pages["checkeq"]=["checkeq [-dx] [file ...] - Check equation delimiters, .EQ and .EN."]
pages["tsort"]=["tsort [file] - Topological order from pairs. Limit 80 nodes and 1600 bytes of labels."]
pages["uniq"]=["uniq [-cdu] [-fields] [+chars] [file] - Count, select duplicates or select unique lines. Use > for output."]
pages["cal"]=["cal [month] year - Print a calendar for years 1 through 9999. September 1752 skips the 3rd through the 13th."]
pages["comm"]=["comm [-123] file1 file2 - Merge two sorted inputs. Suppress the columns unique to file1, unique to file2 or common to both. Use - for one input stream."]
pages["cmp"]=["cmp [-s] [-l] file1 file2 [skip1 [skip2]] - Compare bytes. -s suppresses differences. -l lists byte positions and octal values. A leading zero selects octal offsets."]
pages["sed"]=[
    'sed [-ng] script [file ...] or sed [-ng] [-e script] [-f scriptfile] ... [file ...]',
    'V7 stream editor. -n suppresses default printing. -g makes substitutions global. Repeat -e and -f in execution order. With no file, sed reads a pipe or the console (Ctrl-D to end). A single dash selects standard input.',
    'Select lines by number, $ (last line), /RE/ or a comma-separated inclusive range. Use ! to invert selection and braces to group commands. Separate commands with semicolons or newlines.',
    'Regular expressions: ^ $ . * [a-z] [^a-z] and \\( ... \\) with \\1 to \\9. Use \\n to match an embedded newline and // to reuse the previous RE. No extended regex syntax.',
    's/RE/replacement/[gpP] replaces the first match, or all matches with g. Use & for the whole match and \\1 to \\9 for captured text. p prints on success, P prints the first line. An alternate delimiter is allowed. s///w file writes successful results.',
    'p P print all or the first line. d D delete all or the first line. n N read or append the next line. h H copy or append to hold space. g G copy or append from hold space. x exchanges spaces. = prints the line number. l lists escaped text. q quits. y/abc/ABC/ translates characters.',
    ':label defines a target. b branches, t branches on substitution success. With no target they end the cycle. Use a, i or c followed by a backslash and a newline in a script file to append, insert or change text. r file reads after the cycle. w file writes pattern space. Output files are truncated during compilation. Never use an input file as output.',
    'Limits: 1024 bytes each for pattern space, hold space and logical script lines, 47 instructions, 1800 bytes of compiled text and expressions, 20 nested groups, 12 matcher frames. Use ASCII text. Shell pipes are staged. Prefer a file argument for large inputs.',
    "Examples: sed -n '2,5p' file  /  sed 's/^/ > /' file  /  sed -n 's/^\\([^:]*\\):.*/\\1/p' file",
]
pages["fgrep"]=["fgrep [-bchilnsvx] [-e pattern] [-f patterns] [pattern] [file ...] - Literal matching. Count, hide filenames, ignore case, list files, number lines, silence, invert, exact line. Limit 1024 bytes of patterns and 511 bytes per input line."]
pages["fgrep"].append("-b prints the zero-based block number of the end of each selected line.")
for tool in ("grep","egrep"):
    pages[tool]=[tool+" [-bchilnsvxy] [-e pattern] [-f file] [pattern] [file ...]",
        "Read files, a pipe or console input (Ctrl-D to finish). -b block number, -c count, -h hide filenames, -i or -y ignore ASCII case, -l list files, -n line numbers, -s silent, -v invert, -x whole line. Shell success requires a match. Errors also print a diagnostic.",
        "Use ^ $ . * and ranges [a-z] or [^0-9]. Lines up to 1024 bytes.",
        r"Basic V7 expressions. Use \( and \) for capture and \1 to \9 for references." if tool=="grep" else "Extended V7 expressions include groups (), alternatives |, + and ?. Example: egrep '^(red|blue) [0-9]+$' rows"]
pages["ed"].append("Use /pattern/ to print a matching line or s/pattern/text/ to replace the first match on one line. Replacement text is literal.")
pages["vi"].append("Search with /pattern and n. Substitution accepts V7 basic patterns and literal replacement text. Regex searches use lines up to 511 bytes.")

pages["look"]=["look [-df] [-tx] word [file] - Prefix lookup. -d ignores punctuation, -f folds case, -tx stops at x. Supply a file if /usr/dict/words is absent."]
pages["split"]=["split [-lines] [file|- [prefix]] - Default 1000 lines per file, suffix aa through zz. Existing files are protected."]
pages["factor"]=["factor [number ...] - Print prime factors of unsigned 32-bit integers. Reads stdin without arguments."]
pages["primes"]=["primes [start [stop]] - Print primes from start up to but excluding stop. Use an upper limit or a pipe to head."]
pages["yes"]=["yes [text] - Repeat text or y until interrupted or the reader closes the pipe."]
pages["tty"]=["tty [-s] - Report /dev/console for interactive input. -s returns status only."]
pages["random"]=["random [-er] [divisor] - Sample lines with probability 1/divisor. Integer divisor 1..32767, default 2. -r flushes each selected line. -e returns a random status."]
pages["v7lib"]=["PCC libc: time, alarm, sleep, index, rindex, swab, ltol3, l3tol, atol, srand, rand, dup, pipe, kill, isatty, mkdir, rmdir. Include time.h, string.h, unistd.h, stdlib.h and l3.h as appropriate."]
pages["v7lib"].append("time(ptr) returns seconds or -1 without an RTC. alarm accepts 0..254 seconds. sleep returns remaining seconds. Timed waits and alarms require a running timer.")
pages["alias"]=["Bash: alias [name=word], unalias name. Five entries including l and lf. Interactive sh uses fixed shortcuts. ls has no alias."]
for shell in ("sh","bash"):
    pages[shell].insert(0,"Default aliases: l expands to ls -la and lf to ls -FCa. ls runs without extra flags.")
games={
    "arithmetic":"arithmetic [+-x/] [1..99] - Practice integer arithmetic. Enter q for your score. Division discards the remainder.",
    "backgammon":"backgammon - Play red against the computer. Choose b, i or e. Enter starting points in dice order, separated by spaces. Prefix a minus sign to reverse dice. Use 0 for the bar. Return skips the turn. The computer evaluates up to 128 moves.",
    "chess":"chess - Play white. Enter coordinate moves like e2e4, e1g1 or e7e8n. Promotion defaults to queen. Enter q to quit. The 65C02 engine chooses a one-ply reply. No opening book, save or draw adjudication.",
    "fish":"fish - Play Go Fish. Answer n to skip instructions. Enter A, 2 through 10, J, Q or K. Return shows statistics.",
    "fortune":"fortune [file] - Print one randomly selected line from /usr/games/lib/fortunes or a file up to 65535 bytes.",
    "hangman":"hangman [dictionary] - Guess one lowercase letter per turn. Seven mistakes end a round. Use lowercase words of 7 to 25 letters, one per line.",
    "quiz":"quiz [-t] [-i index] subject answer - Run quiz without arguments for categories. Try quiz state capital or quiz symbol element. Return reveals the answer. -t repeats missed items. Enter :q for the score. Historical V7 data.",
    "lantern":"lantern - Collect three survey markers (*) and return to A before your light runs out. @ marks your position. Use n s e w and q."
}
for name,body in games.items():
    pages[name]=[body,"Installed in /usr/local/bin. Ctrl-C, Ctrl-D or Escape exits interactive play."]
pages["mkfifo"]=["mkfifo path ... - Create a V7 FIFO for scheduled processes. Open both ends before transferring data."]
pages["env"]=["env [-i] [name=value ...] [command ...] - Display or replace exported variables for one command."]
pages["printenv"]=["printenv [name ...] - Print exported values. Returns 1 if any name is missing."]
pages["bash"]=["bash - Start the 2.65BSD shell with Bash extensions. The partial Bash 1.14.7 port is also available as /bin/bash-1.14.7.", "Use set for shell variables, export NAME=value to pass a value to children, env to list exported values and unset NAME to remove a variable."]
pages["jobs"]=["jobs - Show scheduled tasks and process groups. Use fg PID, bg PID or wait PID to select a job."]
pages["mkfifo"].append("Example: mkfifo /tmp/f, then consume < /tmp/f & in the background, produce > /tmp/f and wait.")
pages["bash-2.05b"]=["bash-2.05b [--version | --norc -i | -c command | script] - GNU Bash for 4 MiB RAMWorks. Readline uses apple80 control keys. The shell shares four guest slots with its children. See TECH.TXT for limits. /bin/bash remains 1.14.7."]
pages["bash-1.14.7"]=pages["bash"]
pages["mpcheck"]=["mpcheck - Check scheduled bank switching, fork isolation, execve and wait on the 65C02."]
pages["b2e"]=["b2e expression - Numeric evaluator for Bash 2.05b. Use decimal integers and parentheses. The code banks implement GNU expr.c operations including **, shifts, comparisons and ?: with 32-bit values."]
pages["hack"]=Path("rootfs/usr/man/man1/hack.1").read_text().split("\n\n")[1:]
assert not commands-pages.keys(),commands-pages.keys()
pages['curses']=["Single screen, immediate output. Include <curses.h>. Compile with cc -c demo.c then cc -o demo demo.o -lcurses. Use initscr(), move(row,col), addch(c), addstr(s), refresh(), getch(), clear(), erase(), endwin(). Coordinates start at zero. LINES and COLS query the active console. No windows or colors."]
pages['ioctl']=["Include <sys/ioctl.h>. Declare struct winsize ws. ioctl(1,TIOCGWINSZ,&ws) returns 0 on success and -1 on error. Read ws.ws_row and ws.ws_col. Pixel sizes are zero. The console is shared by descriptors 0, 1 and 2."]
pages['index']=["man commande  |  Espace : suite  |  q : quitter","\n".join(
    "".join(f"{n:<12}" for n in sorted(pages)[i:i+6]).rstrip()
    for i in range(0,len(pages),6))]
dest=Path("rootfs/usr/man/man1")
dest.mkdir(parents=True,exist_ok=True)
for topic,items in pages.items():
    lines=[topic.upper()+"(1)    BSD65 0.25",""]
    for entry in items:
        entry=html.unescape(entry).replace("**","").replace("`","").replace("’","'").replace("œ","oe").replace("—","-").replace("…","...")
        for line in unicodedata.normalize("NFKD",entry).encode("ascii","ignore").decode().splitlines():
            lines.extend(textwrap.wrap(line,76,break_on_hyphens=False) or [""])
        lines.append("")
    (dest/(topic+".1")).write_text("\n".join(lines))
print(len(pages),"manual pages")
