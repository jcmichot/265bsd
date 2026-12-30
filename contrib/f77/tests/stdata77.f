      PROGRAM DAT
      CALL INC
      CALL INC
      END
      SUBROUTINE INC
      INTEGER I,J
      DATA I /10/,J /-2/
      SAVE I
      I=I+1
      J=J+1
      PRINT *,I
      PRINT *,J
      END
