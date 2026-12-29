# Finding 1622: the driver of a coroutine converted its value in the realm of the job that resumed it

**Finding 1622, Phase 1622.** A coroutine's body had the right realm for its own steps, because its thread has one of its own. The driver that resumes it from a promise job did not: converting an `await`'s operand or a `return`'s value reads `then`, and a revoked proxy refuses that read with a `TypeError` made in whatever realm is current in the job. In a frame's async function resumed by a page job, that error was the page's `TypeError`, where Chromium gives the frame's.

The cause is that "the current realm" is per thread, and the realm the code expects is the realm of the function that made the coroutine. The job that resumes it has no such realm. The fix records the realm at creation and enters it in the driver, as the call that started the coroutine does.

Measured against Chromium 158 on the four shapes in Phase 1622's table. The proxy's realm and the error's realm are the two things that matter; a page's `Promise` or a page's `then` is not involved.
