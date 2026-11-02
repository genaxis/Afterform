Папки D:\Gamedev / Folders of D:\Gamedev

Assets                       Исходники графики для художника: модели MagicaVoxel и Qubicle, спрайты Aseprite (Source),
                             и готовые файлы, которые забирает игра (Export). Каждый спрайт и модель, сделанные для игры,
                             лежат здесь исходником. Знаки здоровья героев: Assets\Source\Aseprite\Vitals\<Герой>.
                             Art sources for the artist (Source) and the ready files the game imports (Export).
Backups                      Старые версии документов и прежнего прототипа. Не трогать: это история.
                             Old documents and the old prototype: history, leave as is.
Builds                       Собранные игры (Afterform_BuildN и архив .zip для отправки). Вне Perforce.
                             Built games and their .zip archives; not in Perforce.
UnrealEngineProjects\Afterform
    Content                  Ассеты игры (Unreal). / Game assets.
    Source                   Код C++. / C++ code.
    Config                   Настройки проекта. / Project settings.
    Documents                GDD (Word), данные (Excel), трекер, пакеты задач по ролям, Discord, заметки разработчика
                             (Documents\Text\Eng\Afterform_DevNotes_Eng.md). / Design, data, tracker, task packs, notes.
    Tools                    Скрипты: импорт моделей и графики, переводы, правки GDD. / Scripts.
    Binaries, Intermediate,  Создаются движком заново, в Perforce не идут; можно удалять, если нужно место.
    Saved, DerivedDataCache  Rebuilt by the engine, never submitted; safe to delete for space.

Perforce: проект = //depot/..., Assets = //depot/SourceArt/..., Backups = //depot/BackupArchive/...
