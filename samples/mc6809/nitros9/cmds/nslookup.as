********************************************************************
* nslookup - look a name up in the name server
*
* nslookup NAME
*
* Asks the name server 10.211.0.3 for NAME's addresses, over a UDP
* socket on a DriveWire virtual channel ("udp connect", which
* scripts/bionic_drivewire.py serves), and prints them. Each datagram
* crosses the channel behind the peer's address, port and length.
*
* This file is part of NitrOS-9's Bionic port and is distributed under
* the GNU General Public License version 2, like NitrOS-9 itself.

                    nam       nslookup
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
name                rmb       2                   the name asked, nul terminated
count               rmb       2                   answers left
qlen                rmb       2                   the query's length
query               rmb       264                 header, then the DNS query
reply               rmb       520                 header, then the answer
                    endsect

                    section   code

udpcmd              fcc       'udp connect 10.211.0.3 53'
                    fcb       C$CR
udpcmdl             equ       *-udpcmd

__start             clr       tries,u
* The name ends at the first space or control character.
                    stx       name,u
nameend             lda       ,x+
                    cmpa      #C$SPAC
                    bhi       nameend
                    clr       -1,x
                    ldx       name,u
                    tst       ,x
                    lbeq      usage
* The header: address 0.0.0.0 and port 0, the default peer
                    leay      query,u
                    clra
                    clrb
                    std       ,y++
                    std       ,y++
                    std       ,y++
                    std       ,y++                the length, set below
* DNS's header: one standard query, recursion desired
                    ldd       #$B10C
                    std       ,y++
                    ldd       #$0100
                    std       ,y++
                    ldd       #1
                    std       ,y++
                    clrb
                    std       ,y++
                    std       ,y++
                    std       ,y++
* Each label of the name, its length first
label               pshs      y                   where its length goes
                    leay      1,y
                    clrb
labchar             lda       ,x+
                    beq       labend
                    cmpa      #'.
                    beq       labend
                    sta       ,y+
                    incb
                    cmpb      #63
                    bls       labchar
                    leas      2,s
                    lbra      usage
labend              stb       [,s]
                    leas      2,s
                    tsta
                    beq       nameok
                    tstb
                    lbeq      usage               an empty label
                    bra       label
nameok              tstb
                    beq       qtail               a trailing dot ended it
                    clr       ,y+                 the root
qtail               ldd       #1                  type A
                    std       ,y++
                    std       ,y++                class IN
                    leax      query,u
                    pshs      x
                    tfr       y,d
                    subd      ,s++
                    std       qlen,u
                    subd      #8
                    std       query+6,u

                    lbsr      PRINTS
                    fcc       /Server:  10.211.0.3/
                    fcb       0
                    lbsr      PUTCR

* A channel, its UDP socket connected to the name server
                    lbsr      TCPOpen
                    lbcs      exit
                    sta       netpath,u
                    leax      udpcmd,pcr
                    ldy       #udpcmdl
                    os9       I$WritLn
                    lbcs      exit
                    leax      reply,u
                    ldy       #80
                    os9       I$ReadLn
                    lbcs      exit
                    lda       ,x
                    cmpa      #'F
                    lbeq      failed
                    lda       netpath,u
                    lbsr      RawPath

ask                 lda       netpath,u
                    leax      query,u
                    ldy       qlen,u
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
                    fcc       /nslookup: no answer/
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
                    cmpy      #512
                    bls       readit
                    ldy       #512
readit              leax      reply+8,u
                    os9       I$Read
                    lbcs      exit

                    leay      reply+8,u           the DNS answer
                    lbsr      PUTCR
                    lda       3,y                 RCODE
                    anda      #$0F
                    bne       notfound
                    lbsr      PRINTS
                    fcc       /Name:    /
                    fcb       0
                    ldx       name,u
                    lbsr      PUTS
                    lbsr      PUTCR
                    ldd       6,y                 the answers
                    std       count,u
                    leax      12,y                the question
                    lbsr      skipname
                    leax      4,x                 its type and class
anslp               ldd       count,u
                    beq       done
                    subd      #1
                    std       count,u
                    lbsr      skipname
                    ldd       ,x                  type
                    cmpd      #1
                    bne       next
                    ldd       8,x                 data length
                    cmpd      #4
                    bne       next
                    lbsr      PRINTS
                    fcc       /Address: /
                    fcb       0
                    leay      10,x
                    lbsr      dotted
                    lbsr      PUTCR
next                ldd       8,x
                    leax      10,x
                    leax      d,x
                    bra       anslp

done                clrb
exit                os9       F$Exit

notfound            lbsr      PRINTS
                    fcc       /** server can't find /
                    fcb       0
                    ldx       name,u
                    lbsr      PUTS
                    lbsr      PUTCR
                    ldb       #E$PNNF
                    bra       exit

failed              lda       #1                  the server's FAIL line
                    ldy       #80
                    os9       I$WritLn
                    ldb       #E$NotRdy
                    bra       exit

usage               lbsr      PRINTS
                    fcc       /Use: nslookup NAME/
                    fcb       0
                    lbsr      PUTCR
                    ldb       #E$IllArg
                    bra       exit

* Past the DNS name at X: labels to a nul, or a pointer
skipname            lda       ,x+
                    beq       skipex
                    cmpa      #$C0
                    bhs       skipptr
                    leax      a,x
                    bra       skipname
skipptr             leax      1,x
skipex              rts

* Prints the address at Y, dotted
dotted              ldb       #4
                    pshs      b
dotlp               clra
                    ldb       ,y+
                    lbsr      PRINT_DEC
                    dec       ,s
                    beq       dotex
                    lbsr      PRINTS
                    fcc       /./
                    fcb       0
                    bra       dotlp
dotex               puls      b,pc

                    endsect
