/**
 * @license
 * SPDX-License-Identifier: Apache-2.0
 */

import { useEffect, useRef, useState } from 'react';
import { Smartphone } from 'lucide-react';
import { usePWAInstall } from './hooks/usePWAInstall';

export default function App() {
  const { isInstallable, isInstalled, install } = usePWAInstall();
  const [isOnline, setIsOnline] = useState(
    typeof navigator !== 'undefined' ? navigator.onLine : true
  );
  const iframeRef = useRef<HTMLIFrameElement | null>(null);

  useEffect(() => {
    const handleOnline = () => setIsOnline(true);
    const handleOffline = () => setIsOnline(false);
    window.addEventListener('online', handleOnline);
    window.addEventListener('offline', handleOffline);
    return () => {
      window.removeEventListener('online', handleOnline);
      window.removeEventListener('offline', handleOffline);
    };
  }, []);

  const navigateIframeSection = (target: 'top' | 'par' | 'calc' | 'sens' | 'ver') => {
    const doc = iframeRef.current?.contentDocument;
    if (!doc) return;
    if (target === 'top') {
      iframeRef.current?.contentWindow?.scrollTo({ top: 0, behavior: 'smooth' });
      return;
    }
    const panel = doc.querySelector<HTMLElement>(`.panel[data-tab="${target}"]`);
    const tabBtn = doc.querySelector<HTMLButtonElement>(`.tab[data-tab="${target}"]`);
    tabBtn?.click();
    panel?.scrollIntoView({ behavior: 'smooth', block: 'start' });
  };

  return (
    <div className="flex h-screen w-full flex-col bg-[#121214] text-[#f0eee4]">
      <header className="flex h-14 shrink-0 items-center justify-between gap-6 border-b border-[#2a2a2e] bg-[#121214] px-4 sm:px-6">
        <a
          href="/"
          className="text-sm font-semibold tracking-tight text-[#f0eee4] whitespace-nowrap shrink-0"
        >
          Biorreactor Serpentín
        </a>

        <nav
          aria-label="Secciones del simulador"
          className="hidden md:flex items-center gap-6 text-xs font-medium text-[#b0b0a8]"
        >
          <button
            type="button"
            onClick={() => navigateIframeSection('top')}
            className="hover:text-white transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            Esquema y KPIs
          </button>
          <button
            type="button"
            onClick={() => navigateIframeSection('par')}
            className="hover:text-white transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            Parámetros
          </button>
          <button
            type="button"
            onClick={() => navigateIframeSection('calc')}
            className="hover:text-white transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            Cálculos
          </button>
          <button
            type="button"
            onClick={() => navigateIframeSection('sens')}
            className="hover:text-white transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            Sensibilidad
          </button>
          <button
            type="button"
            onClick={() => navigateIframeSection('ver')}
            className="hover:text-white transition-colors whitespace-nowrap shrink-0 cursor-pointer"
          >
            Verificación
          </button>
        </nav>

        {isInstallable && !isInstalled && (
          <button
            type="button"
            onClick={() => {
              void install();
            }}
            className="inline-flex items-center gap-2 rounded border border-[#3a3b40] px-3 py-1.5 text-xs font-medium text-[#e6e4d8] transition-colors hover:border-[#5b73a8] hover:text-white whitespace-nowrap shrink-0 cursor-pointer"
          >
            <Smartphone className="h-3.5 w-3.5" aria-hidden="true" />
            Instalar app
          </button>
        )}
      </header>

      <main className="relative flex-1 min-h-0 w-full">
        <iframe
          ref={iframeRef}
          src="/BiorreactorSerpentin.html"
          title="Simulador de biorreactor con serpentín helicoidal"
          className="h-full w-full border-0 bg-[#121214]"
        />

        {!isOnline && (
          <div
            role="status"
            className="fixed bottom-4 left-4 z-40 rounded border border-[#3a3b40] bg-[#1e1e21] px-3 py-1.5 text-xs text-[#f0eee4] shadow-lg"
          >
            Sin conexión — Ejecutando desde caché local
          </div>
        )}
      </main>
    </div>
  );
}
