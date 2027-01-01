"""bozo_add_build_script's test script: writes its argument, the engine's tools folder and whether it runs isolated."""
import os
import sys

out, text = sys.argv[1], sys.argv[2]
with open(out, 'w', encoding='utf-8') as f:
    f.write('%s|%s|%s\n' % (text, os.path.isdir(os.path.join(os.environ['BOZO_ENGINE_TOOLS'], 'native_pack')),
                            sys.flags.isolated))
