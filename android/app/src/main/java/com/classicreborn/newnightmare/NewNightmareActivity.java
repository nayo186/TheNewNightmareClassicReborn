// Alone in the Dark: The New Nightmare - Classic Reborn for Android: SDL's
// activity, starting the engine (libmain.so: the launcher's screen, then the
// game) with the arguments given to the app, for example
//   adb shell am start -n com.classicreborn.newnightmare/.NewNightmareActivity --es args "--level 30"
// It also imports into the app's own UserData folder, which Android lets it
// read and write without asking (src/launcher/androidJava.h): Android's
// folder picker, then a copy of what the chosen folder holds, recognised by
// its contents: the game (a copy of GOG's installation: its levels folder)
// into UserData/Game, or the whole UserData folder of the PC version, as it
// is (saves and improved backgrounds included). And the launcher's downloads
// (Android has no curl) and its updates, the new app handed to Android's
// installer, which asks the player to confirm.
package com.classicreborn.newnightmare;

import android.app.PendingIntent;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.provider.DocumentsContract;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public class NewNightmareActivity extends SDLActivity {
    private static final String TAG = "NewNightmare";
    private static final int REQUEST_IMPORT = 4100;
    private static final String ACTION_INSTALLED = "com.classicreborn.newnightmare.INSTALL_STATUS";

    // Import progress, read by the launcher (importStatus): the values of
    // ImportState in androidJava.h
    private static final int IMPORT_IDLE = 0, IMPORT_PICKING = 1, IMPORT_COPYING = 2,
        IMPORT_DONE = 3, IMPORT_FAILED = 4, IMPORT_CANCELLED = 5;
    private static volatile int sImportState = IMPORT_IDLE;
    private static volatile long sImportCopied = 0, sImportTotal = 0;
    private static String sImportUserData = "";
    private static NewNightmareActivity sActivity;

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    @Override
    protected String[] getArguments() {
        String args = getIntent() != null ? getIntent().getStringExtra("args") : null;
        if (args == null || args.trim().isEmpty())
            return new String[0];
        return args.trim().split(" +");
    }

    @Override
    protected void onCreate(android.os.Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        sActivity = this;
    }

    // ── Import ──────────────────────────────────────────────────────────────

    // From the launcher: opens the folder picker; what it holds goes into
    // userData (the app's UserData folder)
    public static void startImport(String userData) {
        final NewNightmareActivity activity = sActivity;
        if (activity == null || sImportState == IMPORT_PICKING || sImportState == IMPORT_COPYING)
            return;
        sImportUserData = userData;
        sImportCopied = 0;
        sImportTotal = 0;
        sImportState = IMPORT_PICKING;
        activity.runOnUiThread(() -> {
            try {
                activity.startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), REQUEST_IMPORT);
            } catch (Exception e) {
                Log.e(TAG, "No folder picker", e);
                sImportState = IMPORT_FAILED;
            }
        });
    }

    // For the launcher: "state copied total"
    public static String importStatus() {
        return sImportState + " " + sImportCopied + " " + sImportTotal;
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != REQUEST_IMPORT) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            sImportState = IMPORT_CANCELLED;
            return;
        }
        final Uri tree = data.getData();
        sImportState = IMPORT_COPYING;
        new Thread(() -> {
            try {
                sImportState = importFolder(tree) ? IMPORT_DONE : IMPORT_FAILED;
            } catch (Exception e) {
                Log.e(TAG, "Import failed", e);
                sImportState = IMPORT_FAILED;
            }
        }, "ImportGame").start();
    }

    // An entry of a folder chosen in the picker
    private static class Entry {
        String id, name;
        boolean folder;
        long size;
    }

    private List<Entry> children(Uri tree, String folderId) {
        List<Entry> list = new ArrayList<>();
        Uri uri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, folderId);
        String[] columns = {
            DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME,
            DocumentsContract.Document.COLUMN_MIME_TYPE, DocumentsContract.Document.COLUMN_SIZE
        };
        try (Cursor cursor = getContentResolver().query(uri, columns, null, null, null)) {
            while (cursor != null && cursor.moveToNext()) {
                Entry entry = new Entry();
                entry.id = cursor.getString(0);
                entry.name = cursor.getString(1);
                entry.folder = DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2));
                entry.size = cursor.isNull(3) ? 0 : cursor.getLong(3);
                list.add(entry);
            }
        }
        return list;
    }

    private static Entry find(List<Entry> entries, String name, boolean folder) {
        for (Entry entry : entries)
            if (entry.folder == folder && entry.name.equalsIgnoreCase(name))
                return entry;
        return null;
    }

    private long sizeOf(Uri tree, Entry entry) {
        if (!entry.folder)
            return entry.size;
        long total = 0;
        for (Entry child : children(tree, entry.id))
            total += sizeOf(tree, child);
        return total;
    }

    // Of GOG's installation, what the game does not use: manuals, the
    // uninstaller and the store's page cache
    private static boolean leftOutOfGame(Entry entry) {
        String lower = entry.name.toLowerCase(Locale.ROOT);
        return !entry.folder && (lower.endsWith(".pdf") || lower.startsWith("unins") || lower.equals("webcache.zip"));
    }

    // Of the PC's UserData, what belongs to that computer: its logs, settings
    // (another screen, another graphics API), exports and update leftovers
    private static boolean leftOutOfUserData(Entry entry) {
        String lower = entry.name.toLowerCase(Locale.ROOT);
        if (entry.folder)
            return lower.equals("exports") || lower.equals("update");
        return lower.endsWith(".log") || lower.equals("settings.ini") || lower.equals("launcher.ini");
    }

    // A planned copy: an entry of the chosen folder into a folder of the app
    private static class Copy {
        final Entry entry;
        final File into;
        Copy(Entry entry, File into) { this.entry = entry; this.into = into; }
    }

    // What the chosen folder holds and where it goes; false if it is neither
    // the game nor a UserData folder with the game (nothing is copied)
    private boolean importFolder(Uri tree) throws Exception {
        List<Entry> top = children(tree, DocumentsContract.getTreeDocumentId(tree));
        File userData = new File(sImportUserData);
        List<Copy> plan = new ArrayList<>();
        if (find(top, "levels", true) != null) {
            File game = new File(userData, "Game");
            for (Entry entry : top)
                if (!leftOutOfGame(entry))
                    plan.add(new Copy(entry, game));
        } else {
            Entry game = find(top, "Game", true);
            if (game == null || find(children(tree, game.id), "levels", true) == null) {
                Log.i(TAG, "Nothing to import: no levels folder");
                return false;
            }
            for (Entry entry : top)
                if (!leftOutOfUserData(entry))
                    plan.add(new Copy(entry, userData));
        }
        long total = 0;
        for (Copy copy : plan)
            total += sizeOf(tree, copy.entry);
        sImportTotal = total;
        Log.i(TAG, "Importing " + plan.size() + " items, " + total + " bytes");
        byte[] buffer = new byte[1 << 20];
        for (Copy copy : plan) {
            copy.into.mkdirs();
            copyEntry(tree, copy.entry, copy.into, buffer);
        }
        return true;
    }

    private void copyEntry(Uri tree, Entry entry, File folder, byte[] buffer) throws Exception {
        File target = new File(folder, entry.name);
        if (entry.folder) {
            target.mkdirs();
            for (Entry child : children(tree, entry.id))
                copyEntry(tree, child, target, buffer);
            return;
        }
        Uri uri = DocumentsContract.buildDocumentUriUsingTree(tree, entry.id);
        try (InputStream in = getContentResolver().openInputStream(uri);
             OutputStream out = new FileOutputStream(target)) {
            int read;
            while ((read = in.read(buffer)) > 0) {
                out.write(buffer, 0, read);
                sImportCopied += read;
            }
        }
    }

    // ── Downloads and updates ───────────────────────────────────────────────

    // From a launcher's thread: url into path; false if it failed
    public static boolean download(String url, String path, int seconds) {
        HttpURLConnection connection = null;
        try {
            connection = (HttpURLConnection) new URL(url).openConnection();
            connection.setInstanceFollowRedirects(true);
            connection.setConnectTimeout(30000);
            connection.setReadTimeout(seconds * 1000);
            connection.setRequestProperty("User-Agent", "NewNightmare-Launcher");   // GitHub's API asks for one
            if (connection.getResponseCode() != HttpURLConnection.HTTP_OK) {
                Log.e(TAG, "Download of " + url + ": HTTP " + connection.getResponseCode());
                return false;
            }
            File file = new File(path);
            file.getParentFile().mkdirs();
            byte[] buffer = new byte[1 << 16];
            try (InputStream in = connection.getInputStream(); OutputStream out = new FileOutputStream(file)) {
                int read;
                while ((read = in.read(buffer)) > 0)
                    out.write(buffer, 0, read);
            }
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Download of " + url + " failed", e);
            return false;
        } finally {
            if (connection != null)
                connection.disconnect();
        }
    }

    // From the updater's thread: the new app to Android's installer, which
    // asks the player (onNewIntent); false if it could not be handed over
    public static boolean installPackage(String path) {
        final NewNightmareActivity activity = sActivity;
        if (activity == null)
            return false;
        try {
            File file = new File(path);
            PackageInstaller installer = activity.getPackageManager().getPackageInstaller();
            PackageInstaller.SessionParams params = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            int sessionId = installer.createSession(params);
            try (PackageInstaller.Session session = installer.openSession(sessionId)) {
                try (InputStream in = new FileInputStream(file);
                     OutputStream out = session.openWrite("app", 0, file.length())) {
                    byte[] buffer = new byte[1 << 16];
                    int read;
                    while ((read = in.read(buffer)) > 0)
                        out.write(buffer, 0, read);
                    session.fsync(out);
                }
                Intent status = new Intent(activity, NewNightmareActivity.class).setAction(ACTION_INSTALLED);
                int flags = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0);
                PendingIntent pending = PendingIntent.getActivity(activity, 0, status, flags);
                session.commit(pending.getIntentSender());
            }
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Install of " + path + " failed", e);
            return false;
        }
    }

    // Android's installer answers: it needs the player's confirmation
    @Override
    protected void onNewIntent(Intent intent) {
        if (intent != null && ACTION_INSTALLED.equals(intent.getAction())) {
            int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            Log.i(TAG, "Install status " + status + ": " + intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
            if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                Intent confirm = intent.getParcelableExtra(Intent.EXTRA_INTENT);
                if (confirm != null)
                    startActivity(confirm);
            }
            return;
        }
        super.onNewIntent(intent);
    }
}
