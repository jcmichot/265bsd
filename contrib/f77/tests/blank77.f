      PROGRAM BLANK
      INTEGER I
      COMMON I
      I=5
      CALL INC
      PRINT *,I
      END
      SUBROUTINE INC
      INTEGER J
      COMMON J
      J=J+1
      END
