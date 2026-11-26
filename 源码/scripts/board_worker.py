import queue
import threading
import logging
from PySide6.QtCore import QThread, Signal
from digit_link import DigitLink


class BoardThread(QThread):
    reply=Signal(dict)
    problem=Signal(str)
    state=Signal(str)
    def __init__(self,port,firmwares=('DigitMatrix1','DigitOLED1'),timeout=3):
        super().__init__();self.port_name=port;self.jobs=queue.Queue(maxsize=1);self.stop_event=threading.Event()
        self.firmwares=firmwares;self.timeout=timeout
    def run(self):
        link=None
        try:
            def connect():
                last=None
                for baud in (460800,921600):
                    if self.stop_event.is_set():return None
                    candidate=None
                    try:
                        candidate=DigitLink(self.port_name,baud=baud)
                        try:status=candidate.transact(16,timeout=1)
                        except TimeoutError:status=candidate.transact(16,timeout=1)
                        if status.get('fw') not in self.firmwares or status.get('ready')!=1:
                            raise RuntimeError('板卡固件与当前程序不匹配，请更新运行程序。')
                        self.reply.emit(status);self.state.emit('已连接');return candidate
                    except RuntimeError:
                        if candidate:candidate.close()
                        raise
                    except Exception as exc:
                        last=exc
                        if candidate:candidate.close()
                raise last or TimeoutError('板卡未回应')
            self.state.emit('连接中');link=connect()
            while not self.stop_event.is_set():
                try:kind,pixels=self.jobs.get(timeout=.15)
                except queue.Empty:continue
                try:self.reply.emit(link.transact(kind,pixels,timeout=self.timeout))
                except (TimeoutError,OSError) as exc:
                    logging.warning('Transient board communication failure: %s',exc)
                    self.state.emit('重连中');link.close();link=None
                    # Drop the stale frame; after reconnect the GUI submits a new frame.
                    for attempt in range(3):
                        if self.stop_event.wait(.3*(attempt+1)):break
                        try:link=connect();break
                        except (TimeoutError,OSError):
                            if attempt==2:raise
        except Exception as exc:self.problem.emit(str(exc))
        finally:
            if link:
                try:link.transact(17,timeout=1)
                except Exception:pass
                link.close()
    def submit(self,kind,pixels=b''):
        try:self.jobs.put_nowait((kind,pixels));return True
        except queue.Full:return False
    def stop(self):self.stop_event.set();self.wait(int((self.timeout+5)*1000))

