/* Optional Khronos validator. Install under .sdk/gltf locally or in the archive. */
const fs = require('node:fs')
const path = require('node:path')
const archive = path.resolve(process.env.IW_ARCHIVE || path.join(__dirname, '../../IslandWalker64-Archive'))
const validator = '.sdk/gltf/node_modules/gltf-validator'
const local = path.resolve(__dirname, '..', validator)
const validate = require(fs.existsSync(local) ? local : path.join(archive, validator))
const directory = path.join(archive, 'models')

async function check() {
  const scenes = fs.readdirSync(directory).filter(f => f.endsWith('.glb'))
  if (!scenes.length) throw new Error('No GLB models found in ' + directory)
  for (const name of scenes) {
    const data = fs.readFileSync(path.join(directory, name))
    const report = await validate.validateBytes(data, {uri: name, maxIssues: 100})
    const {numErrors, numWarnings, numInfos, messages} = report.issues
    console.log(name, report.info.totalTriangleCount, 'triangles', report.info.animationCount,
      'animations', numErrors, 'errors', numWarnings, 'warnings', numInfos, 'info')
    if (numErrors || numWarnings) {
      console.log(messages.filter(m => m.severity < 2).slice(0, 2))
      process.exitCode = 1
    }
  }
}
check().catch(error => { console.error(error); process.exitCode = 1 })
