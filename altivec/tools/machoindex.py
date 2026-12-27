#!/usr/bin/python
# machoindex.py: list the Mach-O files under some folders of a volume, with
# their MD5 and size. Reads only; writes only to stdout.
#
#   python -E - ROOT DIR... < machoindex.py      (Tiger's Python 2.3, the G5's 2.5)
#   python -E machoindex.py --paths FILE         (the paths of FILE, one a line)
#
# One line per regular file (symbolic links are not followed or listed) whose
# first word is a thin Mach-O magic (0xfeedface, 0xfeedfacf) or the fat magic
# 0xcafebabe with 1 to 19 slices (a Java class file has the same magic and a
# version number of 45 or more in that place):
#   md5 <TAB> size <TAB> /path
# The path is given from ROOT, with a leading '/'. Last line: '# files N macho M'.
# Written for Python 2.3: no set, no sorted, the md5 module.

import sys, os, struct, md5


def kind(path):
    try:
        f = open(path, 'rb')
        head = f.read(8)
        f.close()
    except (IOError, OSError):
        return None
    if len(head) < 8:
        return None
    magic, n = struct.unpack('>II', head)
    if magic in (0xfeedfaceL, 0xfeedfacfL):  # L: on Python 2.3 a bare constant above sys.maxint is negative
        return 'thin'
    if magic == 0xcafebabeL and 0 < n < 20:
        return 'fat'
    return None


def digest(path):
    h = md5.new()
    f = open(path, 'rb')
    while 1:
        b = f.read(1 << 20)
        if not b:
            break
        h.update(b)
    f.close()
    return h.hexdigest()


def one(p, root):
    if kind(p) is None:
        return 0
    try:
        print '%s\t%d\t%s' % (digest(p), os.path.getsize(p), p[len(root):])
    except (IOError, OSError):
        print '# unreadable\t' + p[len(root):]
    return 1


def main():
    nfiles, nmacho = 0, 0
    if sys.argv[1] == '--paths':
        for line in open(sys.argv[2]):
            p = line.rstrip('\n')
            if not p or os.path.islink(p) or not os.path.isfile(p):
                continue
            nfiles += 1
            nmacho += one(p, '')
        print '# files %d macho %d' % (nfiles, nmacho)
        return
    root = sys.argv[1].rstrip('/')
    for d in sys.argv[2:]:
        top = root + '/' + d.strip('/')
        if not os.path.isdir(top):
            print '# missing\t/' + d.strip('/')
            continue
        for dirpath, dirnames, filenames in os.walk(top):
            dirnames.sort()
            filenames.sort()
            for name in filenames:
                p = os.path.join(dirpath, name)
                if os.path.islink(p) or not os.path.isfile(p):
                    continue
                nfiles += 1
                nmacho += one(p, root)
    print '# files %d macho %d' % (nfiles, nmacho)


main()
