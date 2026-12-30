struct large {char pad[2048];int end;};
main(){
    struct large var;
    var.end=497;
    var.pad[2047]=5;
    if(var.end+var.pad[2047]==502)puts80("KROK");
    return 0;
}
