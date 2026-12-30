program large(output);
var a: array[1..4096] of integer;
    s0,s1,s2,s3,s4,s5,s6,s7,s8,s9: integer;
    s10,s11,s12,s13,s14,s15,s16,s17,s18,s19: integer;
    s20,s21,s22,s23,s24,s25,s26,s27,s28,s29: integer;
    s30,s31,s32,s33,s34,s35,s36,s37,s38,s39: integer;
    s40,s41,s42,s43,s44,s45,s46,s47,s48,s49: integer;
    s50,s51,s52,s53,s54,s55,s56,s57,s58,s59: integer;
    s60,s61,s62,s63,s64,s65,s66,s67,s68,s69: integer;
    s70,s71,s72,s73,s74,s75,s76,s77,s78,s79: integer;
    s80,s81,s82,s83,s84,s85,s86,s87,s88,s89: integer;
    s90,s91,s92,s93,s94,s95,s96,s97,s98,s99: integer;
    s100,s101,s102,s103,s104,s105,s106,s107,s108,s109: integer;
    s110,s111,s112,s113,s114,s115,s116,s117,s118,s119: integer;
    s120,s121,s122,s123,s124,s125,s126: integer;
begin
  s0 := 11;
  s26 := 26;
  s126 := 126;
  a[1] := s0;
  a[257] := s26;
  a[4096] := s126;
  writeln(a[1]+a[257]+a[4096])
end.
