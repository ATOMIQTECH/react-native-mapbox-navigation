package expo.modules.mapboxnavigation

import android.os.Handler
import android.os.Looper
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.LifecycleOwner
import kotlin.concurrent.thread

// WARNING: Mapbox turns its motion sensors off only once the closed navigator is finalized, which takes two collections and which an app in the background can put off indefinitely. Collect while the app is hidden, never during a screen transition.
internal object MotionSensorRelease : LifecycleEventObserver {
  private const val TEARDOWN_MS = 1_000L

  fun schedule(app: Lifecycle) {
    if (app.currentState.isAtLeast(Lifecycle.State.STARTED)) app.addObserver(this) else release()
  }

  override fun onStateChanged(source: LifecycleOwner, event: Lifecycle.Event) {
    if (event != Lifecycle.Event.ON_STOP) return
    source.lifecycle.removeObserver(this)
    release()
  }

  private fun release() {
    Handler(Looper.getMainLooper()).postDelayed(
      {
        thread(name = "MotionSensorRelease") {
          repeat(2) {
            Runtime.getRuntime().gc()
            Runtime.getRuntime().runFinalization()
          }
        }
      },
      TEARDOWN_MS
    )
  }
}
