"""Compile and exercise the production C++ archive filter using synthetic ZIPs.

Run python qa/archive_smoke.py from the project root. Uses the native build's
LLVM-MinGW cache on Windows, or clang/clang++ from PATH. No console, network
or account access. All build products are kept in a temporary directory.
"""
import hashlib
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
import warnings
from zipfile import ZipFile, ZIP_STORED, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parents[1]
GAME = "PPSA12345"
USER = "1abc1234"
SAVE = f"{USER}/savedata_prospero/{GAME}/main"
SECOND = f"{USER}/savedata_prospero/{GAME}/slot2"
ANOTHER = f"2abc1234/savedata_prospero/{GAME}/main"
PS4 = f"{USER}/savedata/CUSA98765/"


class ArchiveTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        cls.root = Path(cls.work.name)
        cached = sorted((ROOT/"native"/".cache").glob("llvm-mingw-*/bin"))
        flags = []
        if cached and os.name=="nt":
            cc, cxx = [str(cached[0]/(name+".exe")) for name in ("clang","clang++")]
            if not (cached[0].parent/"include"/"time.h").exists():
                # The cross build needs only the compiler. Unpack the Windows
                # headers and libraries separately for these local tests.
                deps = ROOT/"qa"/".deps"
                sysroot = deps/cached[0].parent.name
                if not (sysroot/"include"/"time.h").exists():
                    with ZipFile(ROOT/"native"/".cache"/"llvm.zip") as zipped:
                        for entry in zipped.infolist():
                            if entry.filename.startswith((sysroot.name+"/include/",sysroot.name+"/x86_64-w64-mingw32/")):
                                zipped.extract(entry,deps)
                flags.append("--sysroot="+str(sysroot))
        else:
            cc, cxx = os.getenv("CC","clang"), os.getenv("CXX","clang++")
        (cls.root/"main.cpp").write_text('''
#include "archive.hpp"
#include <iostream>
int main(int argc,char** argv) {
  if (argc!=5) return 3;
  try {
    std::cout << cs::isolate(argv[1], argv[2], argv[3], argv[4]);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what();
    return 2;
  }
}
''',encoding="ascii")
        cls.binary = cls.root/("filter.exe" if os.name=="nt" else "filter")
        subprocess.run([cc,*flags,"-c",ROOT/"vendor"/"miniz.c","-o","miniz.o"],cwd=cls.root,check=True)
        subprocess.run([cxx,*flags,"-std=c++20","-I",ROOT,"-I",ROOT/"vendor","main.cpp","miniz.o",
                        *(["-static"] if os.name=="nt" else []),"-o",cls.binary],cwd=cls.root,check=True)

    def filter(self,files,*,game=GAME,uid=USER,invalid=False,flip=False,deflate=False):
        src, dest = self.root/"source.zip", self.root/"result.zip"
        dest.unlink(missing_ok=True)
        with warnings.catch_warnings(), ZipFile(src,"w",ZIP_DEFLATED if deflate else ZIP_STORED) as z:
            warnings.simplefilter("ignore",UserWarning)
            for name,content in files:
                z.writestr(name,content)
        if flip:
            data=src.read_bytes()
            self.assertIn(b"SAVE",data)
            src.write_bytes(data.replace(b"SAVE",b"FAIL",1))
        result=subprocess.run([self.binary,src,uid,game,dest],capture_output=True,text=True,timeout=15)
        self.assertEqual(result.returncode,2 if invalid else 0,result.stderr)
        if invalid or not result.stdout:
            self.assertFalse(dest.exists())
            return None
        expected={name:content for name,content in files if name.startswith(uid+"/")}
        with ZipFile(dest) as z:
            self.assertIsNone(z.testzip())
            self.assertEqual({name:z.read(name) for name in z.namelist()},expected)
        digest=hashlib.sha256()
        for name,content in sorted(expected.items()):
            digest.update(name.encode()+b"\x00"+str(len(content)).encode()+b"\x00"+content)
        self.assertEqual(result.stdout,digest.hexdigest())
        return result.stdout

    def test_profiles(self):
        files=[(SAVE,b"SAVE"),(ANOTHER,b"other")]
        self.assertTrue(self.filter(files))
        self.assertTrue(self.filter(files,uid="2abc1234"))
        self.assertIsNone(self.filter(files,uid="3abc1234"))

    def test_dedup(self):
        files=[(SAVE,b"SAVE"),(SECOND,b"2"*(1024*1024+1))]
        first=self.filter(files)
        self.assertEqual(first,self.filter(files[::-1],deflate=True))
        self.assertNotEqual(first,self.filter([(SAVE,b"EDIT"),files[1]]))

    def test_ps4_keys(self):
        image=(PS4+"sdimg_slot",b"image")
        for key in [(PS4+"slot.bin",b"key"),(PS4+"sdimg_slot.bin",b"key")]:
            self.assertTrue(self.filter([image,key],game="CUSA98765"))
            self.filter([key],game="CUSA98765",invalid=True)
        self.filter([image],game="CUSA98765",invalid=True)
        self.filter([image,(PS4+"other.bin",b"key")],game="CUSA98765",invalid=True)

    def test_reject(self):
        for files in [[],[(SAVE,b"")],[(SAVE,b"1"),(SAVE,b"2")],
                      [(SAVE+"/../other",b"x")],[(SAVE.replace(GAME,"PPSA99999"),b"x")]]:
            with self.subTest(files=files):
                self.filter(files,invalid=True)
        self.filter([(SAVE,b"SAVE")],invalid=True,flip=True)


if __name__=="__main__":
    unittest.main(verbosity=2)
