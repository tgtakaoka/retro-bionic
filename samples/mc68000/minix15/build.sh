# Runs in Minix-ST under minix15-install.py, with /usr on its work
# partition and this bundle in the current directory: builds the board's
# system; makes the board's root disk on /dev/hd2, with the system as
# /minix, and its user disk on /dev/hd3, with imandel.c.
B=`pwd`

# The compiler's passes as shipped run out of memory on the kernel.
chmem =250000 /usr/lib/cem || exit 1
for p in cpp opt cg
do
	chmem =150000 /usr/lib/$p || exit 1
done

# The sources, with the board's drivers in place of the ST's.
cd /usr/src/kernel || exit 1
for a in SRC1 SRC2
do
	compress -d <$a.a.Z >$a.a && ar x $a.a && rm $a.a || exit 1
done
for d in mm fs tools
do
	cd /usr/src/$d && compress -d <SRC.a.Z >SRC.a && ar x SRC.a && rm SRC.a || exit 1
done
cd /usr/src/kernel || exit 1
cp $B/bionic.h $B/bnacia.c $B/bnwini.c $B/bnstub.c . || exit 1
patch <$B/kernel.diff || exit 1

# make answers 0 even when it fails: look for what it makes.
cd /usr/src/kernel && make && test -f kernel.mix || exit 1
cd /usr/src/mm && make && test -f mm.mix || exit 1
cd /usr/src/fs && make && test -f fs.mix || exit 1
# build reads each part into memory; as made it runs out on fs.
cd /usr/src/tools && make build && chmem =200000 build || exit 1
make && test -f minix.img || exit 1

# The root disk: the RAM disk's root with the board's /etc and /dev,
# and /usr as it stands, sources and objects included.
mkfs /dev/hd2 32768 || exit 1
/etc/mount /dev/hd2 /user || exit 1
for d in bin etc lib
do
	cpdir -s /$d /user/$d || exit 1
done
mkdir /user/dev /user/tmp /user/usr /user/user || exit 1
chmod 777 /user/tmp
cpdir -ms /usr /user/usr || exit 1
# elvis keeps its temporary files in /usr/tmp.
mkdir /user/usr/tmp || exit 1
chmod 777 /user/usr/tmp
cp $B/rc $B/ttys /user/etc || exit 1
cp /usr/src/tools/minix.img /user/minix || exit 1
sed 's/^root:[^:]*:/root::/' /etc/passwd >/user/etc/passwd || exit 1
cd /user/dev || exit 1
mknod console c 4 0 && mknod tty0 c 4 0 && mknod tty c 5 0 || exit 1
mknod null c 1 3 && mknod mem c 1 1 && mknod kmem c 1 2 || exit 1
mknod ram b 1 0 0 && mknod lp c 6 0 || exit 1
for n in 0 1 2 3
do
	mknod hd$n b 3 $n 32768 && mknod rhd$n c 3 $n || exit 1
done
cd /
/etc/umount /dev/hd2 || exit 1

mkfs /dev/hd3 32768 || exit 1
/etc/mount /dev/hd3 /user || exit 1
(echo "#include <stdio.h>"; cat $B/imandel.c) >/user/imandel.c || exit 1
/etc/umount /dev/hd3 || exit 1
