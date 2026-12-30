      PROGRAM EQCM
      INTEGER I,J
      COMMON /X/ I
      EQUIVALENCE (J,I)
      J=7
      CALL INC
      PRINT *,J
      END
      SUBROUTINE INC
      INTEGER K
      COMMON /X/ K
      K=K+1
      END
