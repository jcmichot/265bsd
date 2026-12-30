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
16 emplacements partages entre disques locaux et montages reseau. V7 rw avec -o rw sur support inscriptible (1016 inodes maximum). Quitter son repertoire et le demonter avant de changer de support.""")
pages["mount"].append("""Montages W5100 en lecture seule
Configurer IPv4 et creer un repertoire distinct par montage sur le disque V7 inscriptible. Sortir de ce repertoire avant de monter ou de demonter. Utiliser uniquement des fichiers publics sur un reseau de confiance.
Le montage indexe 117 entrees au plus. Limites en octets ASCII imprimables, 14 pour un nom, 57 pour le chemin relatif et 45 pour le point de montage. Eviter les espaces. La limite de 6 Mio par fichier depend aussi de la place dans les tables V7.
Chaque montage garde une fenetre de 64 Kio sur disque. Un autre fichier ou une nouvelle fenetre la remplace. Ne pas modifier le partage pendant son utilisation. Pour rafraichir le contenu, demonter et remonter.""")
pages["umount"].append("Exemple avec cd / puis umount /prodos. Pour /net, utiliser nfs umount. Voir man mount.")
pages["smb"].append("""Pour les chemins V7, creer /smb puis monter le partage.
mount -t smbxfs -o ro,guest //192.0.2.10/public /smb
ls -la /smb
cp /smb/note /copie
umount /smb
Le W5100 utilise TCP 445 pour SMB 2.0.2 ou 2.1. NTLMSSP anonyme, sans SPNEGO. Le serveur doit accepter les sessions invitees ou anonymes. La signature obligatoire et le chiffrement ne sont pas pris en charge. Reserver les partages aux donnees publiques sur reseau de confiance. Voir man smbprobe et man mount.""")
pages["smbprobe"].append("Le test ouvre puis ferme le partage. Pour lire un fichier, voir man smb. Pour un point de montage V7, voir man mount.")
pages["nfs"].append("""Pour les chemins V7, creer /nfs puis monter l'export.
mount -t nfs -o ro 192.0.2.11:892/export /nfs
ls -la /nfs
cp /nfs/note /copie
umount /nfs
Les formes IP:892/export et IP:892:/export indiquent le port UDP de mountd. IP:/export selectionne le port 20048. NFSv3 sur UDP 2049, port source 900, AUTH_SYS avec UID et GID 65534. Pas de retransmission automatique. Utiliser un reseau de confiance. Voir man mount.""")
pages["smbmount"]=["Auxiliaire interne de mount -t smbxfs. Voir man mount et man smb."]
pages["nfsmount"]=["Auxiliaire interne de mount -t nfs. Voir man mount et man nfs."]
pages["netindex"]=["Construit les repertoires et les inodes V7 des montages SMB2 et NFSv3. Appel interne. Voir man mount."]
pages["prodos"]=["Voir man mount. Exemple : mount -t prodos /dev/fds6d2 /pro"]
pages["df"]=["df [-hi] [path ...]\nReport each selected filesystem once. Files and directories may be relative. -h uses binary units. -i includes inodes. AUX appears last for an unfiltered list or temporary storage. Example: df -hi / /home", "SMB2 and NFSv3 mounts display dashes for unknown server capacity and inode counts."]
pages["uname"]=["uname [-amnrsv]\n-s system (default), -n hostname, -r release, -v kernel version, -m machine, -a all five in that order. Flags may be combined."]
pages["hostname"]=["hostname | hostname -s | hostname name\nRead /etc/hostname, show the short name or set a persistent name of up to 63 characters. Default: 265bsd.domain.tld."]
pages["dmesg"]=["dmesg\nAffiche /var/log/messages. ***BOOT*** repere chaque demarrage avec la date UTC et la version du noyau si une horloge est disponible.\ndmesg | more"]
pages['ping']=["ping adresse_IP\nTeste la connectivite ICMP du pilote CS8900A. Exemple : ping 192.168.65.1"]
pages["pccx"]=["Passe interne PCC pour etiquettes et tableaux locaux. Voir man pcc."]
pages["pccw"]=["Passe interne PCC pour les calculs sur 32 et 64 bits. Lancer pcc, voir man pcc."]
pages["pcctypes"]=["Internal PCC pass for long names, typedefs and enum constants."]
pages["pccrec"]=["Internal PCC pass for extended struct and union layouts."]
pages["pccframe"]=["Internal PCC pass for large automatic frames on the 65C02."]
pages["pcc16"]=["Passe interne PCC. Indices 16 bits, pages de 512 octets sur RAMWorks puis V7."]
pages["pccg16"]=["Generateur 65C02 sur arbres pagines 16 bits. Appel interne par pcc."]
pages["pccpack"]=["Passe interne PCC. Prepare les fenetres du generateur 65C02. Voir man pcc."]
pages["fstab"]=["/etc/fstab : device directory type options dump pass",
    "Exemple : /dev/hd2 /pro prodos ro 0 0",
    "16 volumes secondaires maximum. Types prodos (ro ou rw), v7 (ro ou rw). noauto desactive le rappel. Le repertoire doit exister. Sans entree, mount -a reprend /etc/mtab, ecrit apres montage et efface par umount.",
    "tmpfs /tmp tmpfs rw,size=auto 0 0. Remplacer auto par 8k ou 256k pour plafonner la memoire commune au demarrage."]
pages["fstab"].append("Les montages SMB2 et NFSv3 sont temporaires. Apres configuration du W5100, les activer avec mount. Voir man mount.")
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
pages["lex"]=['lex [-t] [file.l | -] - Omit the file or use - to read a pipe. Generate lex.yy.c for PCC. -t writes to stdout. Remove old output first. Use cat file | scanner for standard input.', 'Definitions, literal strings, character classes, dot and greedy *, + and ? are available. The longest candidate wins, with ties in source order. No backtracking within a rule, groups, alternation or start conditions. Input is split at LF or 128 bytes. Up to 16 definitions, 24 rules and 6144 source bytes.', 'Example from /usr/src/lang: lex scan.l then cc -o scanner lex.yy.c then cat input | scanner.']
pages["yacc"]=['yacc [-d] [file.y | -] - Omit the file or use - to read a pipe. Generate y.tab.c and optionally y.tab.h. Remove old outputs first. SLR(1) with integer values, %token, %start, %left, %right, %nonassoc and %prec. End each production group with a semicolon. Use final actions with $$ and $1 through $9. Supply yylex, yyerror and main.', 'Limits: 6144 source bytes, 15 terminals, 30 user symbols, 23 productions, 94 item positions, 39 states and 46 parser stack entries. Symbols must be at most 13 bytes. No error recovery, typed values or mid-rule actions.', 'Example from /usr/src/lang: lex math.l then yacc -d math.y then cc -o math y.tab.c then cat formula | math. Expected answer 14.']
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
pages["bash-2.05b"]=["bash-2.05b [--version | --norc -i | -c command | script] - GNU Bash 2.05b WIP8 requires 4 MiB RAMWorks with 28 free high banks. Run bash-2.05b -i to start and exit to return. Readline uses apple80 control keys. The shell shares four guest slots with its children. /bin/bash remains 1.14.7."]
pages["bash-1.14.7"]=pages["bash"]
pages["passwd"]=["passwd [name] - Defaults to your own account. Only root may name another user. Verify the current target password and enter the new password twice."]
pages["su"]=["su [name] - Verify the target password. Default root. Exit restores the previous identity."]
pages["login"]=["login name - Verify a local account with /bin/sh. Exit to log out."]
pages["getty"]=["getty - Prompt for the console user after rc or logout."]
pages["id"]=["id - Show uid, primary gid, login name and up to four supplementary gids prefixed by +."]
pages["chmod"]=["chmod mode path - Owner or root. Octal rwx bits and root-only 4000 (setuid) and 2000 (setgid) on the primary disk. 1000 is reserved."]
pages["chown"]=["chown uid path - Set numeric owner on primary disk as root."]
pages["chgrp"]=["chgrp gid path - Set numeric group on primary disk as root."]
pages["br32"]=["br32 | br32ov","Exercise the 32 KiB AUX arena on 128 KiB with disk swap or on 256 KiB and above with RAMWorks. Both tests allocate 24 KiB, run CPU loops, yield, fork, check independent writes and execute mpcheck in the child. br32ov also replaces an 8 KiB code window twice. The final message is FORK EXEC OK.","A busy or unavailable guest lease prevents launch. See TECH.TXT."]
pages["br32ov"]=pages["br32"]
pages["mpcheck"]=["mpcheck - Check scheduled bank switching, fork isolation, execve and wait on the 65C02."]
pages["b2e"]=["b2e expression - Numeric evaluator for Bash 2.05b. Use decimal integers and parentheses. The code banks implement GNU expr.c operations including **, shifts, comparisons and ?: with 32-bit values."]
pages["hack"]=Path("rootfs/usr/man/man1/hack.1").read_text().split("\n\n")[1:]
pages["dos33"]=["mount -t dos33 [-o rw] device directory - Mount a standard 35-track DOS 3.3 disk. Default ro. On writable images use write or append for text, cp for a new binary or Applesoft SAVE for type A. Locked files cannot be replaced."]
pages["mount"].extend(pages["dos33"])
pages["file"].append("On DOS 3.3 and ProDOS, file reports Applesoft BASIC and Integer BASIC using the catalog type.")
pages["applesoft"]=["applesoft [file] - Enter the ROM prompt or run a tokenized $0801 program. Local console only. EXIT returns normally to the shell. Ctrl-C interrupts the session. Example: applesoft /dos/HELLO","PR#3 selects 80 columns with the block cursor. PR#0 restores 40. Both clear the text window. IN#3 enables the local 80-column keyboard cursor. IN#0 selects plain keyboard input. Other slots are blocked.","At the prompt: CAT or CATALOG [directory], PREFIX [directory], LOAD file, SAVE file, RUN file. NEW clears the program. SAVE atomically replaces a V7 program. Writable DOS 3.3 and ProDOS also support SAVE. Try PREFIX /usr/local/applesoft then CAT and RUN CURVE.BAS. RUN alone starts the program in memory. Use mounted paths. Only tokenized programs linked at $0801 can be loaded.",'PRINT CHR$(4);"command" accepts CAT, CATALOG, PREFIX, LOAD, SAVE, RUN, BLOAD, BSAVE, OPEN, CLOSE, READ, WRITE, APPEND, DELETE and RENAME. Text streams use INPUT, GET and PRINT. ProDOS and DOS 3.3 text writes require -o rw. Close before DELETE or same-directory RENAME. WRITE truncates. CLOSE resets console I/O. End with a carriage return. LOAD replaces the program and stops execution. RUN chains to the target. See /usr/local/265BSD/APPLESOFT.TXT.',"BLOAD file,Aaddr[,Lbytes][,Bbank] and BSAVE file,Aaddr,Lbytes[,Bbank] work directly or after PRINT CHR$(4);. Decimal or $hex. B0 MAIN $400-$BFF or $2000-$5FFF. B1 AUX $400-$7FF only. Keep clear of the BASIC program. Example: BSAVE /tmp/pic,A$2000,L8192.","Allowed monitor CALLs: -936 HOME, -868 CLREOL, -626 CROUT, -198 BELL, -1223 TEXT, -1216 GR. Use trusted code. HGR and HGR2 overwrite their normal MAIN pages. See TECH.TXT."]
pages["video"]=["video - Show the local display lease."]
pages["applesoft"].append("OPEN name,L128 selects 128-byte records. READ name,R2 and WRITE name,R2 select record 2 (zero based). POSITION name,R2 seeks without redirecting. In sequential mode it skips two lines.")
pages["strings"]=["strings [-a] [-f] [-n count] [-t d|o|x] [-o] [file ...]","Scan whole files or a pipe for runs of printable ASCII and tabs. Default 4 bytes, range 1..512. -a is implicit. -f prints filenames. -t displays decimal, octal or hex offsets. -o means -t o. Example: strings /bin/date"]
pages["date"]=["date [-u] [[[[cc]yy]mm]dd]HHMM[.ss] or date +%s","Read or set UTC. Example: date 202612201530.00. Use date -s mmddHHMM[yy[yy]][.ss] for month-first input. Supply a year if the clock is unset. Years 1970..2069. Zero epoch is reserved.","The setting lasts until reboot. No RTC chip is written. Without a timer or calendar the set value is fixed. V7 writes use the new time."]
pages["applesoft"].append("basic is a hard link to applesoft. A program argument sets the initial PREFIX to its parent directory.")
pages["basic"]=pages["applesoft"]
commands.add("basic")
pages['mystery'] = [
    "mystery",
    "Mystery House (Hi-Res Adventure #1) is a 1980 Apple II graphical adventure from On-Line Systems. Roberta Williams designed the game and Ken Williams programmed it.",
    "You and seven strangers are inside a Victorian mansion. Search for treasure and discover who is killing the guests. The story draws on Agatha Christie's And Then There Were None and the text adventure Colossal Cave Adventure.",
    "Press a key after the introduction. Enter one or two English words at the > prompt and press Return. Try LOOK, UP, DOWN, HERE or INVENTORY.",
    "SAVE GAME writes one position in the game directory. RESTORE GAME returns to that position. Use a writable disk. Ctrl-C returns to the shell without saving.",
    "Files under /usr/local/applesoft/mystery include the original STARTUP, MYSTERY, WORLD, WORDS, HGR pictures and the relocated LAUNCH.BAS. Use mystery to select the high-memory Applesoft layout."
]
pages["cc"]=pages["pcc"]=[
    "cc [-kr|-ansi] [-O|-O0] [-mauto|-mx80|-mbrk|-mbrk32] [-V page.o ...] [-E|-S|-c] [-Dname=value] [-o output] file.c",
    "cc [options] [-o output] main.o [more.o | library.a ...]",
    "cc -help or pcc -help prints the option summary. -Dname defines name as 1. -Dname=value sets its replacement. -o path names the output. Use -lcurses with object inputs to link curses. The driver selects the C runtime automatically.",
    "cc and pcc share one inode. K&R is the default. -ansi selects the experimental PCC ANSI 0.9 front end. Use -std=kr for K&R or -std=c89 and -std=c90 for ANSI. Model aliases include -X and -x80 for X80, -brk for BRK and -brk32 for BRK32. -overlay is an alias for -V. The ANSI dialect is a subset of C89.",
    "Native K&R PCC runs /lib/c2 then /lib/c2b by default. -O enables the same optimization. -O0 keeps the original instructions and still links the installed runtime. -S shows the selected assembly. These rules do not apply to handwritten assembly or the ANSI compiler.",
    "-E preprocesses. -S writes assembly. -c creates a relocatable object. Compile each C file separately. Use fresh output names. The default executable is a.out.",
    "-mauto defaults to classic BRK and promotes large programs to BRK32. -mbrk forces classic BRK. -mbrk32 or -32 selects a 32 KiB AUX arena. -mx80 selects the foreground ABI with a reduced libc. No malloc, fork or file descriptors in X80.",
    "-V page.o selects one overlay per object. Default model with -V is BRK32. From resident code, call overlay(0) for the first page. Check for zero before calling the loaded function. A new page replaces the old code and data. Keep persistent state resident.",
    "BRK and X80 overlays require the companion output.ov at the absolute link-time path. BRK32 embeds the pages. A source build has 47 bytes for its link plan. Use cc -c and link the .o files separately for longer names.",
    "cc -ansi -c extra.c\ncc -mx80 -o demo main.c -V extra.o\ncc -kr -mbrk -o sample sample.c\ncc -ansi -mbrk32 -o demo32 main.c -V extra.o",
]
pages["ld32"]=["ld32 -o prog main.o [-V page.o ...] -lc",
    "Link native PCC objects in BRK32. The 32 KiB AUX arena includes startup, code, DATA, BSS and heap. Each optional overlay shares an 8 KiB window at $A000. Select it from resident code with overlay(index), starting at zero. See man cc."]
pages["ld"].append("Use cc -mx80 for the foreground runtime or cc -mbrk for a strictly classic link. Use cc -mbrk32 to force BRK32. See man cc for -V overlays.")
assert not commands-pages.keys(),commands-pages.keys()
pages['curses']=["Single screen, immediate output. Include <curses.h>. Compile with cc -c demo.c then cc -o demo demo.o -lcurses. Use initscr(), move(row,col), addch(c), addstr(s), refresh(), getch(), clear(), erase(), endwin(). Coordinates start at zero. LINES and COLS query the active console. No windows or colors."]
pages['ioctl']=["Include <sys/ioctl.h>. Declare struct winsize ws. ioctl(1,TIOCGWINSZ,&ws) returns 0 on success and -1 on error. Read ws.ws_row and ws.ws_col. Pixel sizes are zero. The console is shared by descriptors 0, 1 and 2."]
# Keep the original editor's description available under its new name.
pages['vi0']=['vi0 file - historical vi, 64 KiB, single line register (159 bytes).']+pages['vi']
pages['vi']=['vi file - X80, 80x24, 256 KiB. Esc returns to normal mode.',
 'h j k l move. i a I A o O insert. x r D C J edit. u undoes one simple change. gg G 42G :42 move to a line. /pattern and n search.',
 'v characters, V lines, Ctrl-V rectangle. Move, then y copy or d cut. p P paste after or before. 3yy copies three lines, 2dd deletes two.',
 ':w save, :w name copy to new file, :q quit, :q! discard, :wq :x ZZ write and quit.',
 ':10,20 s/tag/sub/g substitutes on lines 10 to 20. :%s/tag/sub/g applies to all lines. Without g only the first match per line changes.',
 'Keep /lib/viex, /lib/vire and /lib/viblock with this build. See /usr/local/265BSD/EDITOR.TXT.']
pages['ee']=pages['ue']=['ee file or ue file - MicroEMACS 3.6. Ctrl-X s saves, Ctrl-X q quits.',
 'Ctrl-A/E line edges. Ctrl-B/F left/right. Ctrl-P/N up/down. Ctrl-S/R search. Esc . sets mark, Esc w copies, Ctrl-W cuts, Ctrl-Y pastes.',
 'See /usr/local/265BSD/EDITOR.TXT.']
pages['nano']=['nano [file] - GNU nano 1.0.9 tiny port. Ctrl-O saves, Ctrl-X exits.',
 'Ctrl-R inserts a file. Ctrl-W searches. Esc r replaces. Esc a sets mark. Ctrl-K cuts, Ctrl-U pastes. Hard wrap at 72 columns on short typed lines.',
 'See /usr/local/265BSD/EDITOR.TXT.']
pages['vi'].append("Mounted SMB and NFS files are read-only. Use :w /copy to write a new local copy. The current buffer keeps its original name.")
pages['ee'].append("For a mounted read-only file, first use cp /smb/note /copy and then ee /copy to edit the local copy.")
pages['nano'].append("Mounted SMB and NFS files are read-only. Press Ctrl-O and give a new local path to save your changes.")
topics=sorted(set(pages) | {'pc','pix','pxp','rsync'})
pages['index']=["man commande  |  Espace : suite  |  q : quitter","\n".join(
    "".join(f"{n:<12}" for n in topics[i:i+6]).rstrip()
    for i in range(0,len(topics),6))]
pages["ftp"] = [
    "ftp [-i] [host [port]]\nftp host get|put file",
    "Open an interactive session on port 21. Use open host [port] at ftp>. Press Return at Name for anonymous login. Password input is hidden. FTP is unencrypted. Use a trusted network.",
    "? or help lists commands. status shows the transfer mode. user name retries login. close disconnects. bye exits.",
    "pwd, cd path, cdup, ls, dir, nlist, mkdir, rmdir, delete, rename old new, size, modtime, system and quote command operate on the server.",
    "lpwd, lcd path and lls operate on the local V7 disk. Local filenames have at most 14 characters. Use lcd to change directory.",
    "get remote [local] refuses an existing file. reget remote [local] resumes an existing binary file using REST. Check the prefix first. put local [remote] may replace a remote file. append adds to a remote file.",
    "mget, mput, mdelete take a list or one pattern. Use * and ?. Keep batches under 959 bytes of names. Answer y to confirm each file. prompt toggles confirmation. -i starts without prompts.",
    "binary is the default. ascii converts text line endings. passive toggles between EPSV with PASV fallback and active PORT. hash, bell and verbose toggle feedback."
]
dest=Path("rootfs/usr/man/man1")
dest.mkdir(parents=True,exist_ok=True)
for topic,items in pages.items():
    lines=[topic.upper()+"(1)    2.65BSD 0.27.39",""]
    for entry in items:
        entry=html.unescape(entry).replace("**","").replace("`","").replace("’","'").replace("œ","oe").replace("—","-").replace("…","...")
        for line in unicodedata.normalize("NFKD",entry).encode("ascii","ignore").decode().splitlines():
            lines.extend(textwrap.wrap(line,76,break_on_hyphens=False) or [""])
        lines.append("")
    (dest/(topic+".1")).write_text("\n".join(lines))
print(len(pages),"manual pages")
