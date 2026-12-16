// Bradley Christensen - 2022-2026
//
// Runs before the game starts. Keeps /Save on IndexedDB so saves and settings survive a reload: the files are copied
// into memory before main runs, and FileUtils::FlushPersistentStorage copies them back after each write.
//
if (typeof ENVIRONMENT_IS_PTHREAD === "undefined" || !ENVIRONMENT_IS_PTHREAD)
{
    Module["preRun"] = Module["preRun"] || [];
    Module["preRun"].push(function()
    {
        FS.mkdir("/Save");
        FS.mount(IDBFS, { autoPersist: false }, "/Save");

        addRunDependency("loadSaveFolder");
        FS.syncfs(true, function(error)
        {
            if (error)
            {
                console.error("Could not read the save folder from IndexedDB:", error);
            }
            removeRunDependency("loadSaveFolder");
        });
    });
}
