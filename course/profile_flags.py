"""The options that change native courses or depend on private marker actors.

The runtime must interpret every converted marker in exactly the same way
as the converter did. Options affecting only the UI and controls may change
between builds without invalidating a cached course set.
"""
import json

FEATURES=('backdrops','opening-view','clampy','cloud-blocks','exclusives','palms','pokey','pow-blocks','rail-blocks','rotors','sky-gate','tilt-platforms','towers','rolling-hills','pipe-hills','coin-motion','icicles','ice-snake','floes','signs','bolt-mushrooms','secrets','tile-variants','crystals','beams','sea-enemies','flora','caps','larry-blocks')
VERSION=5

def signature(features):
    return (json.dumps({'format':VERSION,'course_features':sorted(set(features)&set(FEATURES))},
                       sort_keys=True,separators=(',',':'))+'\n').encode('ascii')

def generated(env):
    def enabled(flag):
        if flag=='backdrops':
            return bool(env.get('NSMB_DUAL_BACKDROPS'))
        return env.get('TWIN_'+flag.upper().replace('-','_'))=='1'
    return signature(flag for flag in FEATURES if enabled(flag))

def check(cache,features):
    path=cache/'course-options.json'
    if 'world-one' in features and (cache/'world-one-options.json').is_file():
        path=cache/'world-one-options.json'
    if not path.is_file() or path.read_bytes()!=signature(features):
        raise ValueError("Prepared courses use a different set of features. "
                         "Build once without --prepared to refresh the cache.")
