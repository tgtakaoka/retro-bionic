********************************************************************
* sntp - set the clock from a time server
*
* sntp [SERVER [HOURS]]
*
* Asks SERVER, pool.ntp.org by default, for the time in SNTP (RFC 4330)
* over a UDP socket on a DriveWire virtual channel ("udp connect", which
* scripts/bionic_drivewire.py serves), adds HOURS, the time zone, such
* as +9 or -5, and sets the clock with F$STime; it prints the server's
* time, in UTC.
*
* This file is part of NitrOS-9's Bionic port and is distributed under
* the GNU General Public License version 2, like NitrOS-9 itself.

                    nam       sntp
                    ttl       program module

                    section   __os9
type                equ       Prgrm
lang                equ       Objct
attr                equ       ReEnt
rev                 equ       $00
edition             equ       1
stack               equ       200
                    endsect

                    section   bss
netpath             rmb       1
tries               rmb       1
wait                rmb       1
neg                 rmb       1                   the zone is west of Greenwich
zone                rmb       2                   its hours
server              rmb       2                   the server's name, nul terminated
num                 rmb       4                   32-bit work
utc                 rmb       4                   the server's seconds from 1900
divisor             rmb       2
remain              rmb       2
count               rmb       1
low7                rmb       1
days                rmb       2
year                rmb       2
month               rmb       1
time                rmb       6                   F$STime's: year-1900, month, day, h, m, s
cmd                 rmb       80
request             rmb       56                  header, then the SNTP packet
reply               rmb       72
                    endsect

                    section   code

defserver           fcc       'pool.ntp.org'
                    fcb       0
udpcmd              fcc       'udp connect '
udpcmdl             equ       *-udpcmd
port                fcc       ' 123'
                    fcb       C$CR
portl               equ       *-port
mdays               fcb       31,28,31,30,31,30,31,31,30,31,30,31

__start             clr       tries,u
                    clr       neg,u
                    clr       zone,u
                    clr       zone+1,u
* The server: the first word, or pool.ntp.org
                    bsr       skipsp
                    lda       ,x
                    cmpa      #C$SPAC
                    bhi       named
                    leay      defserver,pcr
                    sty       server,u
                    lbra      args
named               stx       server,u
nameend             lda       ,x+
                    cmpa      #C$SPAC
                    bhi       nameend
                    clr       -1,x
                    cmpa      #C$CR
                    beq       args
* The zone: [+|-]HOURS
                    bsr       skipsp
                    lda       ,x
                    cmpa      #'+
                    beq       sign
                    cmpa      #'-
                    bne       hours
                    inc       neg,u
sign                leax      1,x
hours               lda       ,x
                    cmpa      #C$SPAC
                    bls       args
                    lbsr      DEC_BIN
                    lbcs      usage
                    cmpd      #14
                    lbhi      usage
                    std       zone,u
                    bra       args

skipsp              lda       ,x+
                    cmpa      #C$SPAC
                    beq       skipsp
                    leax      -1,x
                    rts

* "udp connect SERVER 123"
args                leay      cmd,u
                    leax      udpcmd,pcr
                    ldb       #udpcmdl
cp1                 lda       ,x+
                    sta       ,y+
                    decb
                    bne       cp1
                    ldx       server,u
cp2                 lda       ,x+
                    beq       cp3
                    sta       ,y+
                    bra       cp2
cp3                 leax      port,pcr
                    ldb       #portl
cp4                 lda       ,x+
                    sta       ,y+
                    decb
                    bne       cp4

* The request: header, address 0.0.0.0 and port 0, the default peer,
* then 48 bytes, mode 3 (client), version 3
                    leay      request,u
                    ldb       #56
clrreq              clr       ,y+
                    decb
                    bne       clrreq
                    ldd       #48
                    std       request+6,u
                    lda       #$1B
                    sta       request+8,u

* A channel, its UDP socket connected to the server
                    lbsr      TCPOpen
                    lbcs      exit
                    sta       netpath,u
                    leax      cmd,u
                    ldy       #80
                    os9       I$WritLn
                    lbcs      exit
                    leax      reply,u
                    ldy       #72
                    os9       I$ReadLn
                    lbcs      exit
                    lda       ,x
                    cmpa      #'F
                    lbeq      failed
                    lda       netpath,u
                    lbsr      RawPath

ask                 lda       netpath,u
                    leax      request,u
                    ldy       #56
                    os9       I$Write
                    lbcs      exit
                    lda       #50                 five seconds of tenths
                    sta       wait,u
waitlp              lda       netpath,u
                    ldb       #SS.Ready
                    os9       I$GetStt
                    bcc       answer
                    ldx       #6
                    os9       F$Sleep
                    dec       wait,u
                    bne       waitlp
                    inc       tries,u
                    lda       tries,u
                    cmpa      #3
                    blo       ask
                    lbsr      PRINTS
                    fcc       /sntp: no answer/
                    fcb       0
                    lbsr      PUTCR
                    ldb       #E$NotRdy
                    lbra      exit

answer              lda       netpath,u
                    leax      reply,u
                    ldy       #8
                    os9       I$Read
                    lbcs      exit
                    ldy       reply+6,u           the datagram's length
                    cmpy      #64
                    bls       readit
                    ldy       #64
readit              leax      reply+8,u
                    os9       I$Read
                    lbcs      exit
                    cmpy      #48
                    lblo      short

* The transmit time's seconds, from 1900: printed in UTC
                    ldd       reply+8+40,u
                    std       num,u
                    ldd       reply+8+42,u
                    std       num+2,u
                    ldd       num,u
                    std       utc,u
                    ldd       num+2,u
                    std       utc+2,u
                    lbsr      breakdown
* SERVER: YYYY/MM/DD HH:MM:SS UTC
                    ldx       server,u
                    lbsr      PUTS
                    lbsr      PRINTS
                    fcc       /: /
                    fcb       0
                    ldd       year,u
                    lbsr      PRINT_DEC
                    lda       time+1,u
                    ldb       #'/
                    lbsr      field
                    lda       time+2,u
                    ldb       #'/
                    lbsr      field
                    lda       time+3,u
                    ldb       #C$SPAC
                    lbsr      field
                    lda       time+4,u
                    ldb       #':
                    lbsr      field
                    lda       time+5,u
                    ldb       #':
                    lbsr      field
                    lbsr      PRINTS
                    fcc       / UTC/
                    fcb       0
                    lbsr      PUTCR
* then set with the zone added
                    ldd       utc,u
                    std       num,u
                    ldd       utc+2,u
                    std       num+2,u
                    ldb       zone+1,u
                    beq       local
zonelp              tst       neg,u
                    bne       west
                    ldd       num+2,u
                    addd      #3600
                    std       num+2,u
                    ldd       num,u
                    adcb      #0
                    adca      #0
                    std       num,u
                    bra       zonenx
west                ldd       num+2,u
                    subd      #3600
                    std       num+2,u
                    ldd       num,u
                    sbcb      #0
                    sbca      #0
                    std       num,u
zonenx              dec       zone+1,u
                    bne       zonelp

local               lbsr      breakdown
                    leax      time,u
                    os9       F$STime
                    lbcs      exit
                    clrb
exit                os9       F$Exit

* Prints the separator in B, then A in two digits
field               pshs      a
                    lbsr      PUTC                the separator
                    puls      b
                    cmpb      #10
                    bhs       two
                    pshs      b
                    ldb       #'0
                    lbsr      PUTC
                    puls      b
two                 clra
                    lbsr      PRINT_DEC
                    rts

failed              lda       #1                  the server's FAIL line
                    ldy       #72
                    os9       I$WritLn
                    ldb       #E$NotRdy
                    bra       exit

short               lbsr      PRINTS
                    fcc       /sntp: short answer/
                    fcb       0
                    lbsr      PUTCR
                    ldb       #E$Read
                    bra       exit

usage               lbsr      PRINTS
                    fcc       /Use: sntp [SERVER [HOURS]]/
                    fcb       0
                    lbsr      PUTCR
                    ldb       #E$IllArg
                    bra       exit

* num, seconds from 1900, to year and time: 86400 is 128 * 675.
breakdown
                    lda       num+3,u
                    anda      #$7F
                    sta       low7,u
                    ldb       #7
shr7                lsr       num,u
                    ror       num+1,u
                    ror       num+2,u
                    ror       num+3,u
                    decb
                    bne       shr7
                    ldd       #675
                    lbsr      div32
                    pshs      d                   the remainder
                    ldd       num+2,u
                    std       days,u
                    puls      d
                    clr       num,u               remainder * 128 + low7
                    std       num+1,u
                    clr       num+3,u
                    lsr       num+1,u
                    ror       num+2,u
                    ror       num+3,u
                    lda       num+3,u
                    ora       low7,u
                    sta       num+3,u
                    ldd       #3600
                    lbsr      div32
                    pshs      d
                    lda       num+3,u
                    sta       time+3,u            hour
                    clr       num,u
                    clr       num+1,u
                    puls      d
                    std       num+2,u
                    ldd       #60
                    lbsr      div32
                    stb       time+5,u            second
                    lda       num+3,u
                    sta       time+4,u            minute

* The year, from 1900, and the month
                    ldd       #1900
                    std       year,u
yearlp              lbsr      leap
                    ldd       #365
                    adcb      #0                  366 in a leap year
                    adca      #0
                    pshs      d
                    ldd       days,u
                    cmpd      ,s
                    blo       yeardone
                    subd      ,s++
                    std       days,u
                    ldd       year,u
                    addd      #1
                    std       year,u
                    bra       yearlp
yeardone            leas      2,s
                    ldd       year,u
                    subd      #1900
                    stb       time,u
                    lda       #1
                    sta       month,u
                    leax      mdays,pcr
monthlp             ldb       ,x+
                    lda       month,u
                    cmpa      #2
                    bne       mlen
                    lbsr      leap
                    adcb      #0
mlen                clra
                    pshs      d
                    ldd       days,u
                    cmpd      ,s
                    blo       monthdone
                    subd      ,s++
                    std       days,u
                    inc       month,u
                    bra       monthlp
monthdone           leas      2,s
                    lda       month,u
                    sta       time+1,u
                    ldb       days+1,u
                    incb
                    stb       time+2,u
                    rts

* Carry set if year is a leap year: every fourth, 1900 not (to 2099)
leap                pshs      d
                    ldd       year,u
                    cmpd      #1900
                    beq       notleap
                    andb      #3
                    bne       notleap
                    puls      d
                    orcc      #Carry
                    rts
notleap             puls      d
                    andcc     #^Carry
                    rts

* num /= D; D = the remainder. Unsigned, 32 by 16 bits.
div32               std       divisor,u
                    clra
                    clrb
                    std       remain,u
                    lda       #32
                    sta       count,u
divlp               lsl       num+3,u
                    rol       num+2,u
                    rol       num+1,u
                    rol       num,u
                    rol       remain+1,u
                    rol       remain,u
                    ldd       remain,u
                    subd      divisor,u
                    bcs       divno
                    std       remain,u
                    inc       num+3,u
divno               dec       count,u
                    bne       divlp
                    ldd       remain,u
                    rts

                    endsect
