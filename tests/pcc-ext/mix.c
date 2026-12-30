typedef int index_t;
struct mixed {char hdr[512]; index_t last;};
main(){
    struct mixed x;
    x.last=229;
    if(x.last==229)puts80("KROK");
    return 0;
}
