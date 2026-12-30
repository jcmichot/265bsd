      PROGRAM CS
      CHARACTER*5 A(2)
      A(1)='ABCDE'
      A(2)='12345'
      A(2)(2:4)=A(1)(2:3)
      PRINT *,A(2)
      PRINT *,A(1)(:2)
      PRINT *,LEN(A(2)(3:))
      END
