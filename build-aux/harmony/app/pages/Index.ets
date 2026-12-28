import { common } from '@kit.AbilityKit';
import { display } from '@kit.ArkUI';
import entry from 'libentry.so';

@Entry
@Component
struct Index {
  private controller: XComponentController = new XComponentController();

  aboutToAppear(): void {
    try {
      const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
      entry.setDirs(context.resourceDir, context.filesDir);
      const d = display.getDefaultDisplaySync();
      entry.setDensity(d.densityPixels);
    } catch (e) {
    }
  }

  build() {
    Column() {
      XComponent({
        id: 'gtk-surface',
        type: XComponentType.SURFACE,
        libraryname: 'entry',
        controller: this.controller
      })
        .width('100%')
        .height('100%')
    }
    .width('100%')
    .height('100%')
  }
}
