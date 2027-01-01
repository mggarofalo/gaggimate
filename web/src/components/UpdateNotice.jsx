import { updateNotices } from '../utils/imageState.js';

// Settings, System: says when the last update of either board was rolled back, and when the display's new
// firmware is still checking itself (spec image-rollback). English only, like the fork's other components.
export function UpdateNotice({ status }) {
  const notices = updateNotices(status);
  if (notices.length === 0) return null;
  return (
    <div className='flex flex-col gap-2 md:col-span-2'>
      {notices.map(notice => (
        <div
          key={notice.key}
          id={`update-notice-${notice.key}`}
          role='status'
          className={`alert ${notice.level === 'warning' ? 'alert-warning' : 'alert-info'}`}
        >
          <span>{notice.text}</span>
        </div>
      ))}
    </div>
  );
}
