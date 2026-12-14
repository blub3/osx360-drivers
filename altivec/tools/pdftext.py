# Writes the text of every page of a PDF, one block per page.
# Runs on the G5 (Mac OS X 10.5, system Python 2.5 with PyObjC and PDFKit).
#
#   python pdftext.py "/Library/Application Support/Shark/Helpers/PowerPC Help.app/Contents/Resources/PPCISA.pdf" ppcisa.txt
#
# The output is the input of extract_list.py. It is Apple's text and is not
# committed.
import sys
from Foundation import NSURL
from Quartz import PDFDocument

url = NSURL.fileURLWithPath_(sys.argv[1])
doc = PDFDocument.alloc().initWithURL_(url)
out = open(sys.argv[2], "w")
for i in range(doc.pageCount()):
    s = doc.pageAtIndex_(i).string()
    if s is None:
        s = u""
    out.write("=====PAGE %d=====\n" % i)
    out.write(s.encode("utf-8"))
    out.write("\n")
out.close()
print doc.pageCount()
