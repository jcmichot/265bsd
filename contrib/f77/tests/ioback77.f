      PROGRAM BACK
      INTEGER*2 N
      OPEN(10,FILE='back77.out')
      N=23
      WRITE(10,100) N
      N=-9
      WRITE(10,100) N
      ENDFILE 10
      REWIND 10
      READ(10,100) N
      PRINT *,N
      READ(10,100) N
      PRINT *,N
      BACKSPACE 10
      READ(10,100) N
      PRINT *,N
      CLOSE(10)
  100 FORMAT(I5)
      END
