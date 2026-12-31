import { photoAccessHelper } from '@kit.MediaLibraryKit';
import { fileIo as fs } from '@kit.CoreFileKit';
import bridge from 'libcamelliaBack.so';

async function pickPhoto(request: number): Promise<void> {
  let file: fs.File | undefined;
  let result = -1;
  try {
    const options = new photoAccessHelper.PhotoSelectOptions();
    options.MIMEType = photoAccessHelper.PhotoViewMIMETypes.IMAGE_TYPE;
    options.maxSelectNumber = 1;
    const selection = await new photoAccessHelper.PhotoViewPicker().select(options);
    if (selection.photoUris.length > 0) {
      file = await fs.open(selection.photoUris[0], fs.OpenMode.READ_ONLY);
      result = file.fd;
    }
  } catch (error) {
    result = -2;
  } finally {
    // Native code duplicates the descriptor before returning.
    bridge.photoResult(request, result);
    if (file) {
      try {
        fs.closeSync(file);
      } catch (error) {
        console.warn('Could not close the selected photo');
      }
    }
  }
}

export function installPhotoPicker(): void {
  bridge.registerPhotoPicker((request: number): void => {
    pickPhoto(request);
  });
}
