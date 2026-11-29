"""Interface local do LFA. O executável em C processa os autômatos."""

import argparse
import json
import os
import subprocess
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory


# Localiza os arquivos do clone a partir deste módulo, qualquer que seja o diretório de execução.
RAIZ = Path(__file__).resolve().parent.parent
ESTATICOS = RAIZ / 'web' / 'static'
ARQUIVOS = {
    '/': ('index.html', 'text/html'),
    '/estilo.css': ('estilo.css', 'text/css'),
    '/interface.js': ('interface.js', 'text/javascript'),
    '/diagrama.js': ('diagrama.js', 'text/javascript'),
}
TITULOS = {
    'afd_a': 'Termina em a',
    'afd_b': 'Quantidade par de b',
    'ramificacoes_lambda': 'AFN com vários iniciais e transições λ',
}
MAX_CORPO = 16 * 1024 * 1024


class EntradaMotorInvalida(ValueError):
    pass


# Valida a presença de um texto e o codifica em UTF-8 para o motor.
def texto(dados, campo, *, vazio=False):
    valor = dados.get(campo)
    if not isinstance(valor, str) or (not vazio and not valor):
        raise ValueError(f'Informe {campo}.')
    return valor.encode('utf-8')


# Prepara as entradas, chama o executável em C e retorna o JSON que ele produziu.
def executar(motor, dados):
    if not isinstance(dados, dict):
        raise ValueError('Envie um objeto JSON.')
    opcao = dados.get('opcao')
    if type(opcao) is not int or not 0 <= opcao <= 10:
        raise ValueError('Escolha uma opção válida.')
    a = texto(dados, 'a')
    b = texto(dados, 'b') if 6 <= opcao <= 8 else None
    argumentos = [str(motor), str(opcao) if opcao else 'validar', 'a.json']
    palavra = b''
    if b is not None:
        argumentos.append('b.json')
    if opcao == 5:
        formato = dados.get('formato')
        if formato not in ('texto', 'simbolos'):
            raise ValueError('Selecione texto ou lista JSON para testar a palavra.')
        argumentos.append(formato)
        palavra = texto(dados, 'palavra', vazio=True)

    # A pasta exclusiva mantém os arquivos de A e B isolados entre requisições.
    with TemporaryDirectory(prefix='lfa_web_') as temporario:
        pasta = Path(temporario)
        (pasta / 'a.json').write_bytes(a)
        if b is not None:
            (pasta / 'b.json').write_bytes(b)
        processo = subprocess.run(argumentos, cwd=pasta, input=palavra, capture_output=True, timeout=90)
    if processo.returncode == 1:
        raise EntradaMotorInvalida(processo.stderr.decode('utf-8', errors='replace').strip())
    if processo.returncode != 0 or not processo.stdout:
        raise RuntimeError('O processamento em C foi interrompido.')
    return processo.stdout


# Envia o nome e o autômato ao mesmo gravador usado pelo terminal.
def salvar_em_saidas(motor, dados):
    if not isinstance(dados, dict):
        raise ValueError('Envie um objeto JSON.')
    nome = texto(dados, 'nome')
    substituir = dados.get('substituir', False)
    if type(substituir) is not bool or b'\n' in nome or b'\r' in nome:
        raise ValueError('Informe um nome de arquivo válido.')
    entrada = nome + b'\n' + texto(dados, 'a')
    argumentos = [str(motor), 'salvar', 'substituir' if substituir else 'novo']
    processo = subprocess.run(argumentos, cwd=RAIZ, input=entrada, capture_output=True, timeout=90)
    if processo.returncode:
        erro = processo.stderr.decode('utf-8', errors='replace').strip()
        if processo.returncode == 1:
            raise EntradaMotorInvalida(erro)
        if processo.returncode == 3:
            raise FileExistsError(erro)
        raise RuntimeError(erro or 'O gravador em C foi interrompido.')
    return processo.stdout.decode('utf-8').rstrip('\r\n')


class ServidorLFA(ThreadingHTTPServer):
    # Vincula o executável e o catálogo ao servidor que atende as requisições.
    def __init__(self, endereco, motor, pasta_entradas=RAIZ / 'entradas'):
        self.motor = motor.resolve(strict=True)
        self.pasta_entradas = pasta_entradas
        super().__init__(endereco, RequisicaoLFA)


class RequisicaoLFA(BaseHTTPRequestHandler):
    # Envia o corpo da resposta com os cabeçalhos de tipo, codificação e tamanho.
    def responder(self, status, corpo, tipo='application/json'):
        self.send_response(status)
        self.send_header('Content-Type', f'{tipo}; charset=utf-8')
        self.send_header('Content-Length', str(len(corpo)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(corpo)

    # Serializa respostas produzidas pelo próprio servidor, como o catálogo.
    def responder_json(self, status, objeto):
        self.responder(status, json.dumps(objeto, ensure_ascii=False).encode('utf-8'))

    # Consulta o catálogo atual ou serve os arquivos que compõem a página.
    def do_GET(self):
        if self.path == '/api/exemplos':
            entradas = []
            for arquivo in sorted(self.server.pasta_entradas.glob('*'), key=lambda item: item.name):
                if arquivo.suffix.lower() != '.json' or not arquivo.is_file():
                    continue
                item = dict(nome=arquivo.name, titulo=TITULOS.get(arquivo.stem, arquivo.stem))
                try:
                    item['conteudo'] = arquivo.read_text(encoding='utf-8-sig')
                except (OSError, UnicodeError):
                    item['erro'] = f'Não foi possível ler {arquivo.name} como JSON em UTF-8.'
                entradas.append(item)
            self.responder_json(HTTPStatus.OK, entradas)
        elif self.path in ARQUIVOS:
            nome, tipo = ARQUIVOS[self.path]
            self.responder(HTTPStatus.OK, (ESTATICOS / nome).read_bytes(), tipo)
        else:
            self.responder_json(HTTPStatus.NOT_FOUND, {'erro': 'Página não encontrada.'})

    # Valida a requisição de operação e traduz o resultado do motor para HTTP.
    def do_POST(self):
        salvando = self.path == '/api/salvar'
        if self.path != '/api/operar' and not salvando:
            self.responder_json(HTTPStatus.NOT_FOUND, {'erro': 'Operação não encontrada.'})
            return
        if self.headers.get_content_type() != 'application/json':
            self.responder_json(HTTPStatus.UNSUPPORTED_MEDIA_TYPE, {'erro': 'Envie um corpo JSON.'})
            return
        try:
            tamanho = int(self.headers.get('Content-Length', '-1'))
            if not 0 < tamanho <= MAX_CORPO:
                raise ValueError('O corpo da requisição deve ter até 16 MiB.')
            dados = json.loads(self.rfile.read(tamanho).decode('utf-8'))
            if salvando:
                caminho = salvar_em_saidas(self.server.motor, dados)
            else:
                saida = executar(self.server.motor, dados)
        except FileExistsError as erro:
            self.responder_json(HTTPStatus.CONFLICT, {'erro': str(erro)})
        except EntradaMotorInvalida as erro:
            self.responder_json(HTTPStatus.UNPROCESSABLE_ENTITY, {'erro': str(erro)})
        except (UnicodeError, json.JSONDecodeError):
            self.responder_json(HTTPStatus.BAD_REQUEST, {'erro': 'O corpo deve ser um JSON válido em UTF-8.'})
        except ValueError as erro:
            self.responder_json(HTTPStatus.BAD_REQUEST, {'erro': str(erro)})
        except subprocess.TimeoutExpired:
            self.responder_json(HTTPStatus.GATEWAY_TIMEOUT, {'erro': 'A operação excedeu o tempo de processamento.'})
        except (OSError, RuntimeError) as erro:
            self.log_error('%s', erro)
            mensagem = 'Falha ao gravar em saidas/.' if salvando else 'Falha ao executar o núcleo em C.'
            self.responder_json(HTTPStatus.INTERNAL_SERVER_ERROR, {'erro': mensagem})
        else:
            if salvando:
                self.responder_json(HTTPStatus.CREATED, {'caminho': caminho})
            else:
                self.responder(HTTPStatus.OK, saida)


# Seleciona o executável e inicia o servidor na porta local indicada.
def main():
    nome = 'lfa_lote.exe' if os.name == 'nt' else 'lfa_lote'
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--motor', type=Path, default=RAIZ / 'bin' / nome)
    parser.add_argument('--porta', type=int, default=8000)
    args = parser.parse_args()
    if not args.motor.is_file():
        parser.error('Compile o motor com compilar.ps1 -Web no Windows ou make bin/lfa_lote no Linux.')
    try:
        with ServidorLFA(('127.0.0.1', args.porta), args.motor) as servidor:
            print(f'Laboratório LFA em http://127.0.0.1:{servidor.server_port}', flush=True)
            servidor.serve_forever()
    except KeyboardInterrupt:
        return
    except (OSError, OverflowError) as erro:
        parser.exit(1, f'Falha ao iniciar o servidor local na porta {args.porta}. {erro}\n')


if __name__ == '__main__':
    main()
