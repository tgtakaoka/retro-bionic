# Builds Minix 2.0.4 for the Bionic 8086 board, under minix2-build.py's
# runner or on Minix itself: the kernel with the board's console and
# timer, the boot image as /minix, the boot monitor without its HLTs,
# and the root file system's setup. Run from this bundle's directory.
B=`pwd`

cd /usr && patch -p1 <$B/minix2.diff || exit 1
cp $B/bnuart.c /usr/src/kernel || exit 1

# The monitor idles by polling: the debugger ends a run at a HLT.
# ATTENTION: the stock /usr/mdec/boot will do once the debugger lets a
# HLT with interrupts on wait for INTR.
cd /usr/src/boot && make boot && cp boot /usr/mdec/boot || exit 1
make clean

cd /usr/src/tools || exit 1
make programs || exit 1
test -f image || exit 1

# The image as /minix, which the monitor boots by default.
rm -rf /minix
cp image /minix || exit 1
cp /usr/mdec/boot /boot || exit 1
make clean

# The root file system: /usr on the second partition, the USART console
# alone, no clock chip to read, the board's own greeting, and a name
# after Tanenbaum's "LINUX is obsolete".
cp $B/fstab $B/ttytab $B/issue $B/hostname.file /etc || exit 1

# The network, which the monitor's "n" starts: inet on a pseudo IP
# network, SLIP on tty00 to the host.
cp $B/inet.conf $B/rc.net $B/hosts /etc || exit 1
sed -e 's/readclock || intr date -q/intr date -q/' </etc/rc >/tmp/rc &&
    mv /tmp/rc /etc/rc
sed -e "s/TZ='GMT0'/TZ='JST-9'/" </etc/profile >/tmp/profile &&
    mv /tmp/profile /etc/profile
# Tanenbaum's account, ast, with the password "amsterdam", where he
# taught, for telnet: login takes an empty password only on the console.
sed -e 's/^ast:\*:/ast:##ast:/' </etc/passwd >/tmp/passwd &&
    mv /tmp/passwd /etc/passwd
echo 'ast:amtzLgh09kl3I:8:3:::' >>/etc/shadow
exit 0
