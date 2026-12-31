// Resolve the two DevEco-bundled packages without installing a second copy or creating symlinks.
const Module = require('node:module');
const path = require('node:path');
const resolve = Module._resolveFilename;
Module._resolveFilename = function (name, ...args) {
    if (/^@ohos\/hvigor(?:-ohos-plugin)?(?:\/|$)/.test(name))
        name = path.join(process.env.DEVECO_STUDIO_HOME, 'tools/hvigor', name.slice(6));
    return resolve.call(this, name, ...args);
};
