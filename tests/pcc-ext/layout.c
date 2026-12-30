struct large {char pad[32768];};
main(){if(sizeof(struct large)==32768)puts80("KROK");return 0;}
