      PROGRAM SIX
      INTEGER*2 A,B,C,D,E,F
      A=1
      B=2
      C=3
      D=4
      E=5
      F=6
      CALL SUM(A,B,C,D,E,F)
      PRINT *,A
      PRINT *,F
      END
      SUBROUTINE SUM(A,B,C,D,E,F)
      INTEGER*2 A,B,C,D,E,F
      A=A+B+C+D+E+F
      F=F+1
      END
