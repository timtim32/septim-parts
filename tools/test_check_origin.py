"""python3 -I tools/test_check_origin.py: tries check_origin.py on small repositories made here."""
import contextlib
import importlib.util
import io
import os
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('check_origin', os.path.join(HERE, 'check_origin.py'))
check_origin = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check_origin)

ROW = '| `part/a.cpp` | somebody | own | None |\n'


class CheckOrigin(unittest.TestCase):
    def says(self, files):
        """What the check prints for a repository with these files, or nothing when all is good."""
        with tempfile.TemporaryDirectory() as root:
            subprocess.run(['git', 'init', '-q', root], check=True)
            for name, content in {'ORIGIN.md': ROW, 'part/a.cpp': 'int a;\n', **files}.items():
                path = os.path.join(root, name)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'wb') as f:
                    f.write(content if isinstance(content, bytes) else content.encode())
            subprocess.run(['git', '-C', root, 'add', '-A', '-f'], check=True)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                bad = check_origin.main(root)
            return out.getvalue() if bad else ''

    def test_good(self):
        self.assertEqual(self.says({'part/builder.txt': 'users and home, and/or Users'}), '')

    def test_row(self):
        self.assertIn('no row in ORIGIN.md: part/b.cpp', self.says({'part/b.cpp': ''}))

    def test_build_folder(self):
        for name in ('build/a.txt', 'build-san/a.txt', 'build2/x/a.txt', 'part/build/a.txt'):
            self.assertIn('in a build folder: ' + name, self.says({name: ''}))

    def test_own_path(self):
        for path in ('/' + 'Users/me/x', '-I/' + 'Users/me/x', '/' + 'home/me/x', 'C:' + '\\Users\\me',
                     'd:' + '\\\\Users\\\\me', 'C:/' + 'Users/me'):
            said = self.says({'part/notes.md': 'one\n' + path + '\n'})
            self.assertIn('part/notes.md:2', said)
            self.assertNotIn(path, said)
        self.assertIn('part/a.bin:1', self.says({'part/a.bin': b'\0\xff/' + b'Users/me\0'}))


if __name__ == '__main__':
    unittest.main()
