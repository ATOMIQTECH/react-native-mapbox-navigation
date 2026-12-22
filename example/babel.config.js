module.exports = function (api) {
  api.cache(true)
  const expo = require.resolve('expo/package.json')
  return {
    presets: [require.resolve('babel-preset-expo', { paths: [expo] })],
  }
}
