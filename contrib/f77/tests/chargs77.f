      PROGRAM CA
      CHARACTER*3 A
      A='ABC'
      CALL CHANGE(A)
      PRINT *,A
      END
      SUBROUTINE CHANGE(S)
      CHARACTER*3 S
      S(2:2)='X'
      END
