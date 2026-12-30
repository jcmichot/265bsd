      PROGRAM LOG
      INTEGER I
      I=2
      IF (I.EQ.2) I=7
      IF (I.EQ.7) PRINT *,I
      IF (I.EQ.3) PRINT *,99
      IF (I.EQ.7) CALL ADD(I)
      PRINT *,I
      END
      SUBROUTINE ADD(J)
      INTEGER J
      J=J+2
      END
