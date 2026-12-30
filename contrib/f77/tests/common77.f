      PROGRAM CMN
      INTEGER I,J
      COMMON /PAIR/ I,J
      I=3
      J=10
      CALL ADD
      PRINT *,I
      PRINT *,J
      END
      SUBROUTINE ADD
      INTEGER K,L
      COMMON /PAIR/ K,L
      K=K+5
      L=L*2
      END
