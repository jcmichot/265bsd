#ifdef PASCAL_X80
int program(int argc,char **argv)
#else
int main(int argc,char **argv)
#endif
{
    int ok;
#ifdef PASCAL_X80
    static char path[32], nextpass[24], args[128];
    int i;
    if (argc > 3 && (argc & 1) && strlen(argv[2]) <= 14) {
        strcpy(path,"/tmp/pcjob/");
        strcat(path,argv[2]);

    } else
#endif
    if(argc!=3) return pass_error("usage: Pascal input output");
    if(!in_open(&input,argv[1])) return pass_error("pascal: input");
#ifdef PASCAL_X80
    if (!out_open(&dest,*path ? path : argv[2])) {
#else
    if(!out_open(&dest,argv[2])){
#endif
        in_close(&input);
        return pass_error("pascal: dest unavailable");
    }
#ifdef SYMBOL_PASS
    ok=run_generator();
#else
    ok=translate();
#endif
#ifdef DIAGNOSE
    if(!ok)DIAGNOSE();
#endif
    in_close(&input);
#ifdef PASCAL_X80
    /* A completed stage chains directly to the next X80 image. The
     * only durable product needed by PCC is the final generated C. */
    if (ok && argc > 3) {
#ifdef SIMPLE_LAYOUT
        /* The I/O pass has already normalized the token stream. Neither
         * layout nor data lowering is needed for plain scalar programs. */
        if (argc >= 9 && !complex_layout && !strcmp(argv[3],"layout") &&
            !strcmp(argv[5],"data")) {
            argv += 4;
            argc -= 4;
        }
#endif
#ifdef INLINE_POST
        /* Without intrinsic tokens the post pass is the identity. */
        if (argc == 5 && !dest.ino && !strcmp(argv[3],"post") &&
            !memchr(dest.data,'z',dest.count)) {
            dest.path = "/tmp/pcjob/g.c";
            return out_end(&dest,1) ? 0 : pass_error("pascal: final source");
        }
#endif
        if (strlen(argv[3]) > 12 || strspn(argv[3],"abcdefghijklmnopqrstuvwxyz") != strlen(argv[3]))
            return pass_error("pascal: stage");
        strcpy(nextpass, "/lib/pas");
        strcat(nextpass,argv[3]);
        if (!dest.ino && dest.count) {
            handoff(2, dest.data);
            strcpy(args,"@#");
            utoa(dest.count, args+2, 10);
        } else {
            if (!out_end(&dest,1))
                return pass_error("pascal: spool");
            strcpy(args,path);
        }
        for (i=4;i<argc;i++) {
            const char *part = argc == 5 ? "/tmp/pcjob/g.c" : argv[i];
            if (strlen(args)+strlen(part)+2 > sizeof(args))
                return pass_error("pascal: stage arguments");
            strcat(args," ");
            strcat(args,part);
        }
        strcpy(os->arguments,args);
        os->command=nextpass;
        os->monitor->m->refresh=7;
        return 0;
    }
#endif
    if(!out_end(&dest,ok)) return pass_error("pascal: invalid or unsupported source");
    pass_ok(PASS_MESSAGE);
    return 0;
}
