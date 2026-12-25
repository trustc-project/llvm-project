import os
import lit.formats

config.name = 'concurrent-rv'
config.test_format = lit.formats.ShTest(True)
config.suffixes = ['.txt']
config.test_source_root = os.path.dirname(__file__)
clang = os.environ.get('CLANG', 'clang')
config.substitutions.append(('%clang', clang))
# 要求 cmop/rv-monitor 可用
config.available_features.add('crv')
