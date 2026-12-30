      REAL FUNCTION F77SQR(X)
      REAL X,Y
      INTEGER*2 I
      Y=X
      IF(Y.LT.1.0) Y=1.0
      DO 10 I=1,24
      Y=(Y+X/Y)*0.5
   10 CONTINUE
      F77SQR=Y
      END
      DOUBLE PRECISION FUNCTION F77DSQ(X)
      DOUBLE PRECISION X,Y
      INTEGER*2 I
      Y=X
      IF(Y.LT.1D0) Y=1D0
      DO 10 I=1,32
      Y=(Y+X/Y)*0.5D0
   10 CONTINUE
      F77DSQ=Y
      END
      SUBROUTINE F77RED(X,Y)
      REAL X,Y
      Y=X
   10 IF(Y.GT.3.14159265) THEN
      Y=Y-6.2831853
      GOTO 10
      ENDIF
   20 IF(Y.LT.-3.14159265) THEN
      Y=Y+6.2831853
      GOTO 20
      ENDIF
      END
      REAL FUNCTION F77SIN(X)
      REAL X,Y,T,S
      INTEGER*2 I,J
      CALL F77RED(X,Y)
      T=Y
      S=Y
      J=2
   30 T=-T*Y*Y/(J*(J+1))
      S=S+T
      J=J+2
      IF(J.LT.16) GOTO 30
      F77SIN=S
      END
      REAL FUNCTION F77COS(X)
      REAL X,Y,T,S
      INTEGER*2 I,J
      CALL F77RED(X,Y)
      T=1.0
      S=1.0
      J=1
   30 T=-T*Y*Y/(J*(J+1))
      S=S+T
      J=J+2
      IF(J.LT.15) GOTO 30
      F77COS=S
      END
      REAL FUNCTION F77EXP(X)
      REAL X,T,S
      INTEGER*2 I
      T=1.0
      S=1.0
      DO 10 I=1,20
      T=T*X/I
      S=S+T
   10 CONTINUE
      F77EXP=S
      END
      SUBROUTINE F77LR(X,Y,Z)
      REAL X,Y,Z
      Y=(X-1.0)/(X+1.0)
      Z=Y*Y
      END
      REAL FUNCTION F77LOG(X)
      REAL X,Y,T,S,Z
      INTEGER*2 I,J
      CALL F77LR(X,Y,Z)
      T=Y
      S=Y
      J=3
   10 T=T*Z
      S=S+T/J
      J=J+2
      IF(J.LT.43) GOTO 10
      F77LOG=2.0*S
      END
