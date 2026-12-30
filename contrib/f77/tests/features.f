      PROGRAM T
      INTEGER*2 I,A(3),S
      S=0
      DO 10 I=1,3
      A(I)=I*2
      S=S+A(I)
   10 CONTINUE
      IF (S.EQ.12) THEN
      CALL INC(S)
      ELSE
      S=0
      ENDIF
      GOTO 20
      S=0
   20 PRINT *,S
      END
      SUBROUTINE INC(N)
      INTEGER*2 N
      N=N+1
      RETURN
      END
