      PROGRAM ARGS
      INTEGER*2 S
      INTEGER L
      S=8
      L=70000
      CALL ADD(S,L)
      PRINT *,S
      PRINT *,L
      END
      SUBROUTINE ADD(A,B)
      INTEGER*2 A
      INTEGER B
      A=-A
      B=B+1
      END
