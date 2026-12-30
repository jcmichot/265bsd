      PROGRAM EQUI
      INTEGER I,IX,J,K
      EQUIVALENCE (I,IX,J),(K,I)
      I=4
      IX=IX+2
      PRINT *,J
      K=9
      PRINT *,I
      END
