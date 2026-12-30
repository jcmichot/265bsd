      PROGRAM SAV
      INTEGER I
      I=1
      CALL INC(I)
      I=0
      CALL INC(I)
      END
      SUBROUTINE INC(K)
      INTEGER K,J
      SAVE J
      IF (K.EQ.1) J=10
      J=J+1
      PRINT *,J
      END
