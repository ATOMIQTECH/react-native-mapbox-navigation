package expo.modules.mapboxnavigation

import android.view.View
import androidx.appcompat.app.AppCompatActivity
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.LifecycleOwner
import androidx.lifecycle.LifecycleRegistry
import androidx.lifecycle.setViewTreeLifecycleOwner
import androidx.lifecycle.setViewTreeViewModelStoreOwner
import androidx.savedstate.setViewTreeSavedStateRegistryOwner

internal class SessionLifecycle(private val activity: AppCompatActivity) : LifecycleOwner, LifecycleEventObserver {
  private val registry = LifecycleRegistry(this)

  override val lifecycle: Lifecycle
    get() = registry

  init {
    activity.lifecycle.addObserver(this)
  }

  fun own(view: View) {
    view.setViewTreeLifecycleOwner(this)
    view.setViewTreeViewModelStoreOwner(activity)
    view.setViewTreeSavedStateRegistryOwner(activity)
  }

  fun end() {
    activity.lifecycle.removeObserver(this)
    if (registry.currentState != Lifecycle.State.INITIALIZED) registry.currentState = Lifecycle.State.DESTROYED
    MotionSensorRelease.schedule(activity.lifecycle)
  }

  override fun onStateChanged(source: LifecycleOwner, event: Lifecycle.Event) {
    registry.handleLifecycleEvent(event)
  }
}
