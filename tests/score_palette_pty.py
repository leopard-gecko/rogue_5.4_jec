"""Exercise the actual palette adapter on 8-color and 256-color terminals."""
import os
import sys
import pexpect

for term in ("xterm", "xterm-256color"):
    app = pexpect.spawn(os.path.abspath(sys.argv[1]), env=dict(os.environ, TERM=term),
                        dimensions=(24, 80), timeout=10)
    app.expect_exact(b"score palette PASS")
    app.expect(pexpect.EOF)
    app.close()
    assert app.exitstatus == 0, (term, app.exitstatus)
    print(term, "score palette PASS")
