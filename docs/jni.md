# JNI surface of Big Hunter 3.1.2

Extracted by Claude from `libMyGame.so` and the `.dex` files. No game files are needed to work from this.

## Exported by the library (Java calls these)

- `JNI_OnLoad`
- `Java_kakarodJavaLibs_data_KKJAdsAdmob_rewardCallback`
- `Java_kakarodJavaLibs_data_KKJAdsAdmob_startProcess`
- `Java_kakarodJavaLibs_data_KKJAdsAdmob_stopProcess`
- `Java_kakarodJavaLibs_data_KKJAdsAppLovin_rewardCallback`
- `Java_kakarodJavaLibs_data_KKJAdsAppLovin_startProcess`
- `Java_kakarodJavaLibs_data_KKJAdsAppLovin_stopProcess`
- `Java_kakarodJavaLibs_data_KKJAdsPolicy_checkPrivacyCallback`
- `Java_kakarodJavaLibs_data_KKJAdsPolicy_showIDFAWithCallback`
- `Java_kakarodJavaLibs_data_KKJAdsPolicy_showPrivacyConsentFormCallback`
- `Java_kakarodJavaLibs_data_KKJAdsUnity_rewardCallback`
- `Java_kakarodJavaLibs_data_KKJAdsUnity_startProcess`
- `Java_kakarodJavaLibs_data_KKJAdsUnity_stopProcess`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_connectCallback`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_connectCanceled`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_loadAchievementCallback`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_loadAchievementCallbackFinish`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_loadGameDataCallback`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_loadRankCallback`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_loadScoreCallback`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_saveGameDataCallback`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_startProcess`
- `Java_kakarodJavaLibs_data_KKJGameServiceGoogle_stopProcess`
- `Java_kakarodJavaLibs_data_KKJPaymentGoogle_applyProduct`
- `Java_kakarodJavaLibs_data_KKJPaymentGoogle_needNotifyPendingCanceledProducts`
- `Java_kakarodJavaLibs_data_KKJPaymentGoogle_startProcess`
- `Java_kakarodJavaLibs_data_KKJPaymentGoogle_stopProcess`
- `Java_kakarodJavaLibs_utils_KKJSystemUtils_alertBackKeyRelease`
- `Java_kakarodJavaLibs_utils_KKJSystemUtils_lockScene`
- `Java_kakarodJavaLibs_utils_KKJSystemUtils_showAlertNativeCallback`
- `Java_kakarodJavaLibs_utils_KKJSystemUtils_unlockScene`
- `Java_org_cocos2dx_lib_Cocos2dxAccelerometer_onSensorChanged`
- `Java_org_cocos2dx_lib_Cocos2dxActivity_getGLContextAttrs`
- `Java_org_cocos2dx_lib_Cocos2dxAudioFocusManager_nativeOnAudioFocusChange`
- `Java_org_cocos2dx_lib_Cocos2dxBitmap_nativeInitBitmapDC`
- `Java_org_cocos2dx_lib_Cocos2dxHelper_nativeSetAudioDeviceInfo`
- `Java_org_cocos2dx_lib_Cocos2dxHelper_nativeSetContext`
- `Java_org_cocos2dx_lib_Cocos2dxHelper_nativeSetEditTextDialogResult`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeDeleteBackward`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeGetContentText`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeInit`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeInsertText`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeKeyEvent`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeOnPause`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeOnResume`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeOnSurfaceChanged`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeRender`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesBegin`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesCancel`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesEnd`
- `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesMove`

## Java class names found in the library

- `android/content/Context`
- `java/lang/ClassLoader`
- `kakarodJavaLibs/data/KKJAdsAdmob`
- `kakarodJavaLibs/data/KKJAdsAppLovin`
- `kakarodJavaLibs/data/KKJAdsPolicy`
- `kakarodJavaLibs/data/KKJAdsUnity`
- `kakarodJavaLibs/data/KKJGameServiceGoogle`
- `kakarodJavaLibs/data/KKJPaymentGoogle`
- `kakarodJavaLibs/utils/KKJSystemUtils`
- `org/cocos2dx/lib/Cocos2dxDataManager`
- `org/cocos2dx/lib/Cocos2dxDownloader`
- `org/cocos2dx/lib/Cocos2dxHelper`
- `org/cocos2dx/lib/Cocos2dxRenderer`

## Methods

`native`: declared in Java, implemented in the library. `called`: a static Java method whose name and class both appear as strings in the library, so the library **probably** calls it. Not confirmed; calls on objects are not listed.

### `kakarodJavaLibs/data/KKJAdsAdmob`

- called `destroyInterstitial()V`
- called `getAdsNameInterstitial()Ljava/lang/String;`
- called `getAdsNameReward()Ljava/lang/String;`
- called `getIsLoading()Z`
- called `getIsLoadingReward()Z`
- called `getIsReady()Z`
- called `getIsReadyReward()Z`
- called `hide()V`
- called `preload()V`
- called `preloadReward()V`
- called `preloadRewardWithDelay(F)V`
- called `preloadWithDelay(F)V`
- called `setup(Ljava/lang/String;Ljava/lang/String;)V`
- called `show()V`
- called `showWithReward()V`
- native static `rewardCallback()V`
- native static `startProcess()V`
- native static `stopProcess()V`

### `kakarodJavaLibs/data/KKJAdsAppLovin`

- called `destroyInterstitial()V`
- called `getIsLoading()Z`
- called `getIsLoadingReward()Z`
- called `getIsReady()Z`
- called `getIsReadyReward()Z`
- called `hide()V`
- called `preload()V`
- called `preloadReward()V`
- called `preloadRewardWithDelay(F)V`
- called `preloadWithDelay(F)V`
- called `setup()V`
- called `show()V`
- called `showWithReward()V`
- native static `rewardCallback()V`
- native static `startProcess()V`
- native static `stopProcess()V`

### `kakarodJavaLibs/data/KKJAdsPolicy`

- called `checkPrivacy()V`
- called `getIsAllowIDFA()Z`
- called `getIsCanRequestAds()Z`
- called `getIsPrivacyConsentRequired()Z`
- called `getIsPrivacyOptionsRequired()Z`
- called `showIDFAWith()V`
- called `showPrivacyConsentForm()V`
- called `showPrivacyOptionsForm()V`
- native static `checkPrivacyCallback()V`
- native static `showIDFAWithCallback()V`
- native static `showPrivacyConsentFormCallback()V`

### `kakarodJavaLibs/data/KKJAdsUnity`

- called `getIsLoading()Z`
- called `getIsLoadingReward()Z`
- called `getIsReady()Z`
- called `getIsReadyReward()Z`
- called `hide()V`
- called `preload()V`
- called `preloadReward()V`
- called `preloadRewardWithDelay(F)V`
- called `preloadWithDelay(F)V`
- called `setup(Ljava/lang/String;)V`
- called `show()V`
- called `showWithReward()V`
- native static `rewardCallback()V`
- native static `startProcess()V`
- native static `stopProcess()V`

### `kakarodJavaLibs/data/KKJGameServiceGoogle`

- called `connect()V`
- called `deleteGameData()V`
- called `loadAchievement()V`
- called `loadGameData()V`
- called `loadRank(Ljava/lang/String;)V`
- called `loadScore(Ljava/lang/String;)V`
- called `saveAchievement(FLjava/lang/String;)V`
- called `saveGameData(Ljava/lang/String;)V`
- called `saveScore(ILjava/lang/String;)V`
- called `setEnableConnectErrorMessage()V`
- called `showAchievement()V`
- called `showLeaderboard()V`
- native static `connectCallback()V`
- native static `connectCanceled(Z)V`
- native static `loadAchievementCallback(Ljava/lang/String;F)V`
- native static `loadAchievementCallbackFinish()V`
- native static `loadGameDataCallback(Ljava/lang/String;)V`
- native static `loadRankCallback(I)V`
- native static `loadScoreCallback(I)V`
- native static `saveGameDataCallback(Z)V`
- native static `startProcess()V`
- native static `stopProcess()V`

### `kakarodJavaLibs/data/KKJPaymentGoogle`

- called `addAndSaveUserPurchasedKey(Ljava/lang/String;)V`
- called `addProductWithKey(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)V`
- called `buyProductWithKey(Ljava/lang/String;)V`
- called `deleteUserPurchasedKey()V`
- called `getPriceWithKey(Ljava/lang/String;)Ljava/lang/String;`
- called `getUserPurchasedKey()Ljava/lang/String;`
- called `notifyPendingCanceledProducts()V`
- called `removeUserPurchasedKey(Ljava/lang/String;)V`
- called `requestProductsInfo()V`
- called `resetAllPurchasedProducts()V`
- called `restorePendingCompleteProducts(Ljava/lang/String;)V`
- called `restoreProducts()V`
- called `setLicenseKey(Ljava/lang/String;)V`
- called `setPayKey(Ljava/lang/String;)V`
- native static `applyProduct(Ljava/lang/String;)V`
- native static `needNotifyPendingCanceledProducts()V`
- native static `startProcess()V`
- native static `stopProcess()V`

### `kakarodJavaLibs/utils/KKJSystemUtils`

- called `getAppDocumentPath()Ljava/lang/String;`
- called `getBuildVersion()Ljava/lang/String;`
- called `getBuildVersionCode()I`
- called `getGlobalAbsoluteTime()I`
- called `getLocalGMT()I`
- called `getSystemCountryCode()Ljava/lang/String;`
- called `getSystemLanguageCode()Ljava/lang/String;`
- called `getSystemVersion()F`
- called `linkFacebookPage(Ljava/lang/String;Ljava/lang/String;)V`
- called `playDeviceVibrate()V`
- called `playDeviceVibrateCancelled()V`
- called `playDeviceVibratePeek()V`
- called `playDeviceVibratePop()V`
- called `setEnableLog()V`
- called `setEnableTestMode()V`
- called `setSystemLanguageCode(Ljava/lang/String;)V`
- called `sharePost(Ljava/lang/String;Ljava/lang/String;)V`
- called `showAlertWithNativeCallback(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V`
- native static `alertBackKeyRelease()V`
- native static `lockScene()V`
- native static `showAlertNativeCallback(I)V`
- native static `unlockScene()V`

### `org/cocos2dx/lib/Cocos2dxAccelerometer`

- native static `onSensorChanged(FFFJ)V`

### `org/cocos2dx/lib/Cocos2dxActivity`

- native static `getGLContextAttrs()[I`

### `org/cocos2dx/lib/Cocos2dxAudioFocusManager`

- native static `nativeOnAudioFocusChange(I)V`

### `org/cocos2dx/lib/Cocos2dxBitmap`

- native static `nativeInitBitmapDC(II[B)V`

### `org/cocos2dx/lib/Cocos2dxDataManager`

- called `onSceneLoaderBegin()V`
- called `onSceneLoaderEnd()V`
- called `onShaderLoaderBegin()V`
- called `onShaderLoaderEnd()V`
- called `setFrameSize(II)V`
- called `setProcessID(I)V`

### `org/cocos2dx/lib/Cocos2dxDownloader`

- called `cancelAllRequests(Lorg/cocos2dx/lib/Cocos2dxDownloader;)V`
- called `createDownloader(IILjava/lang/String;I)Lorg/cocos2dx/lib/Cocos2dxDownloader;`
- called `createTask(Lorg/cocos2dx/lib/Cocos2dxDownloader;ILjava/lang/String;Ljava/lang/String;)V`
- native `nativeOnFinish(IIILjava/lang/String;[B)V`
- native `nativeOnProgress(IIJJJ)V`

### `org/cocos2dx/lib/Cocos2dxEditBoxHelper`

- native static `editBoxEditingChanged(ILjava/lang/String;)V`
- native static `editBoxEditingDidBegin(I)V`
- native static `editBoxEditingDidEnd(ILjava/lang/String;I)V`

### `org/cocos2dx/lib/Cocos2dxHelper`

- called `conversionEncoding([BLjava/lang/String;Ljava/lang/String;)[B`
- called `deleteValueForKey(Ljava/lang/String;)V`
- called `disableAccelerometer()V`
- called `enableAccelerometer()V`
- called `getAssetsPath()Ljava/lang/String;`
- called `getBoolForKey(Ljava/lang/String;Z)Z`
- called `getCocos2dxPackageName()Ljava/lang/String;`
- called `getCocos2dxWritablePath()Ljava/lang/String;`
- called `getCurrentLanguage()Ljava/lang/String;`
- called `getDoubleForKey(Ljava/lang/String;D)D`
- called `getFloatForKey(Ljava/lang/String;F)F`
- called `getIntegerForKey(Ljava/lang/String;I)I`
- called `getObbAssetFileDescriptor(Ljava/lang/String;)[J`
- called `getSDKVersion()I`
- called `getSafeInsets()[I`
- called `getStringForKey(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;`
- called `getVersion()Ljava/lang/String;`
- called `hasSoftKeys()Z`
- called `init(Landroid/app/Activity;)V`
- called `isCutoutEnabled()Z`
- called `isScreenRound()Z`
- called `setAccelerometerInterval(F)V`
- called `setBoolForKey(Ljava/lang/String;Z)V`
- called `setDoubleForKey(Ljava/lang/String;D)V`
- called `setFloatForKey(Ljava/lang/String;F)V`
- called `setIntegerForKey(Ljava/lang/String;I)V`
- called `setKeepScreenOn(Z)V`
- called `setStringForKey(Ljava/lang/String;Ljava/lang/String;)V`
- called `terminateProcess()V`
- native static `nativeSetAudioDeviceInfo(ZII)V`
- native static `nativeSetContext(Landroid/content/Context;Landroid/content/res/AssetManager;)V`
- native static `nativeSetEditTextDialogResult([B)V`

### `org/cocos2dx/lib/Cocos2dxJavascriptJavaBridge`

- native static `evalString(Ljava/lang/String;)I`

### `org/cocos2dx/lib/Cocos2dxLuaJavaBridge`

- native static `callLuaFunctionWithString(ILjava/lang/String;)I`
- native static `callLuaGlobalFunctionWithString(Ljava/lang/String;Ljava/lang/String;)I`
- native static `releaseLuaFunction(I)I`
- native static `retainLuaFunction(I)I`

### `org/cocos2dx/lib/Cocos2dxRenderer`

- called `setAnimationInterval(F)V`
- native static `nativeDeleteBackward()V`
- native static `nativeGetContentText()Ljava/lang/String;`
- native static `nativeInit(II)V`
- native static `nativeInsertText(Ljava/lang/String;)V`
- native static `nativeKeyEvent(IZ)Z`
- native static `nativeOnPause()V`
- native static `nativeOnResume()V`
- native static `nativeOnSurfaceChanged(II)V`
- native static `nativeRender()V`
- native static `nativeTouchesBegin(IFF)V`
- native static `nativeTouchesCancel([I[F[F)V`
- native static `nativeTouchesEnd(IFF)V`
- native static `nativeTouchesMove([I[F[F)V`

### `org/cocos2dx/lib/Cocos2dxVideoHelper`

- native static `nativeExecuteVideoCallback(II)V`

### `org/cocos2dx/lib/Cocos2dxWebViewHelper`

- native static `didFailLoading(ILjava/lang/String;)V`
- native static `didFinishLoading(ILjava/lang/String;)V`
- native static `onJsCallback(ILjava/lang/String;)V`
- native static `shouldStartLoading(ILjava/lang/String;)Z`

### `org/cocos2dx/lib/GameControllerAdapter`

- native static `nativeControllerAxisEvent(Ljava/lang/String;IIFZ)V`
- native static `nativeControllerButtonEvent(Ljava/lang/String;IIZFZ)V`
- native static `nativeControllerConnected(Ljava/lang/String;I)V`
- native static `nativeControllerDisconnected(Ljava/lang/String;I)V`

