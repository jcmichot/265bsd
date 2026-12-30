struct box {char pad[12000]; int value;};
struct box b;
main(){
    b.pad[11999]=4;b.value=257;
    if(sizeof(b)==12002 && b.pad[11999]+b.value==261)puts80("KROK");
    return 0;
}
