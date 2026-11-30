/**
 * qtclient-mailbox: how a pthread wakes the page's main thread (--js-library of
 * tibia and launcher, see QtclientBrowserRuntime.cmake).
 *
 * Every cross-thread hand-off to the GUI thread goes through Emscripten's
 * proxying mailbox: Qt's QEventDispatcherWasm::wakeUp() for postEvent from a
 * worker thread (QFutureWatcher::finished, queued signals of the asset loader,
 * sound decoders, …), and emscripten_proxy_* calls. Stock Emscripten parks the
 * main thread's mailbox on Atomics.waitAsync, and the sending thread wakes it
 * with Atomics.notify. Safari leaves a waitAsync resolution queued until some
 * unrelated task wakes the event loop (frames, input, network), so on an idle
 * page every worker result reaches Qt late: spritesheets loaded on the asset
 * threads sat until the player moved (tools/safari-poc, and the qtclient-fs
 * Worker's own main-done messages for the same reason).
 *
 * Here the main thread never waits asynchronously; the sender then always
 * falls back to postMessage({cmd: 'checkMailbox'}) — a task, which Safari runs
 * at once. Pthreads keep Emscripten's behaviour (this override reproduces it).
 */
addToLibrary({
  _emscripten_thread_mailbox_await__deps: ['$checkMailbox'],
  _emscripten_thread_mailbox_await: (pthread_ptr) => {
    if (!ENVIRONMENT_IS_PTHREAD) return;
    if (typeof Atomics.waitAsync === 'function') {
      var wait = Atomics.waitAsync(HEAP32, {{{ getHeapOffset('pthread_ptr', 'i32') }}}, pthread_ptr);
      wait.value.then(checkMailbox);
      var waitingAsync = pthread_ptr + {{{ C_STRUCTS.pthread.waiting_async }}};
      Atomics.store(HEAP32, {{{ getHeapOffset('waitingAsync', 'i32') }}}, 1);
    }
  },
});
