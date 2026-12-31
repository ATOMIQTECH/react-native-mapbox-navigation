const { withAppDelegate, withInfoPlist } = require('expo/config-plugins')

const CLASS_DECLARATION = 'class AppDelegate: ExpoAppDelegate {'
const WINDOW_SETUP = /#if os\(iOS\) \|\| os\(tvOS\)\n\s+window = UIWindow\([\s\S]*?#endif\n/u
const SCENE_DELEGATE = `
@objc(SceneDelegate)
class SceneDelegate: ExpoAppSceneDelegate {}
`

function adoptSceneDelegate(source) {
  if (source.includes('ExpoReactNativeFactoryProvider')) return source
  if (!source.includes(CLASS_DECLARATION) || !WINDOW_SETUP.test(source)) {
    throw new Error(
      'withSceneLifecycle: AppDelegate.swift no longer matches the Expo SDK 57 template'
    )
  }
  return (
    source
      .replace(
        CLASS_DECLARATION,
        'class AppDelegate: ExpoAppDelegate, ExpoReactNativeFactoryProvider {'
      )
      .replace(WINDOW_SETUP, '') + SCENE_DELEGATE
  )
}

module.exports = function withSceneLifecycle(config) {
  const withDelegate = withAppDelegate(config, (mod) => {
    mod.modResults.contents = adoptSceneDelegate(mod.modResults.contents)
    return mod
  })
  return withInfoPlist(withDelegate, (mod) => {
    mod.modResults.UIApplicationSceneManifest ??= {
      UIApplicationSupportsMultipleScenes: false,
      UISceneConfigurations: {
        UIWindowSceneSessionRoleApplication: [
          {
            UISceneConfigurationName: 'Default Configuration',
            UISceneDelegateClassName: '$(PRODUCT_MODULE_NAME).SceneDelegate',
          },
        ],
      },
    }
    return mod
  })
}
