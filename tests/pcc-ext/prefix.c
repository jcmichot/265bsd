main(){
    int *p;
    int i=32;
    int data[2048];
    p=data;
    p[2047]=i;
    if(data[2047]==32)puts80("KROK");
    return 0;
}
