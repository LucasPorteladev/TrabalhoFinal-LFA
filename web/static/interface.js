import {desenhar, rotuloSimbolo, transicaoVazia} from './diagrama.js';

const operacoes = new Map([
    [1, ['Unificar estados iniciais', 'Cria um inicial com transições λ para os anteriores.']],
    [2, ['Eliminar transições λ', 'Gera um AFN equivalente sem transições vazias.']],
    [3, ['Converter AFN em AFD', 'Gera um AFD completo a partir do autômato A.']],
    [4, ['Minimizar AFD', 'Completa o AFD e reúne os estados equivalentes alcançáveis.']],
    [5, ['Testar palavra', 'Consulta a aceitação de uma palavra no autômato A.']],
    [6, ['União', 'Aceita palavras de qualquer um dos dois AFDs.']],
    [7, ['Intersecção', 'Aceita palavras comuns aos dois AFDs.']],
    [8, ['Subtração A − B', 'Aceita palavras do AFD A que ficam fora da linguagem de B.']],
    [9, ['Complemento', 'Inverte a aceitação no alfabeto do AFD A.']],
    [10, ['Exportar último resultado', 'Recupera o JSON do autômato gerado nesta aba.']],
]);

// Localiza um elemento da página pelo identificador no HTML.
const id = nome => document.getElementById(nome);
const operacao = id('operacao');
const formato = id('formato-palavra');
const editor = id('dialogo-json');
const dialogoSaida = id('dialogo-saida');
const baseEditor = '{ "automato1": {\n  "alfabeto": ["a"],\n  "estados": ["Q0"],\n  "estados-finais": ["Q0"],\n  "estados-iniciais": ["Q0"],\n  "transicoes": [["Q0", "Q0", "a"]]\n} }';
const estado = {a: null, b: null, resultado: null, visao: 'diagrama', fonte: 'a', ocupado: false};
const fontes = {resultado: 'Resultado', a: 'Autômato A', b: 'Autômato B'};
const operandos = {};
let exemplos = new Map();
let editando;

for (const [numero, [titulo]] of operacoes) operacao.add(new Option(`${numero} · ${titulo}`, numero));
operacao.value = '3';

// Lê a seleção do formulário como o número usado pelo núcleo.
const opcao = () => Number(operacao.value);
// As opções 6 a 8 exigem os dois autômatos.
const binaria = n => n >= 6 && n <= 8;

// Mostra ou limpa o aviso de operação no painel.
function notificar(texto, tipo = '') {
    const aviso = id('aviso');
    aviso.hidden = !texto;
    aviso.className = `notificacao ${tipo}`.trim();
    aviso.textContent = texto;
}

// Guarda o texto da resposta junto dos dados e propaga o erro enviado pelo servidor.
async function respostaJSON(url, opcoes) {
    const resposta = await fetch(url, opcoes);
    const texto = await resposta.text();
    const dados = JSON.parse(texto);
    if (!resposta.ok) {
        const erro = new Error(dados.erro || 'Falha ao consultar o servidor local.');
        erro.status = resposta.status;
        throw erro;
    }
    return {texto, dados};
}

// Envia a escolha e suas entradas ao servidor que executa o motor em C.
function chamarMotor(dados, url = './api/operar') {
    return respostaJSON(url, {
        method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify(dados),
    });
}

// Classifica o autômato para indicar seu tipo junto da entrada e no painel.
function tipoAutomato(automato) {
    // Uma transição vazia caracteriza um AFN com λ.
    if (automato.transicoes.some(([, , s]) => transicaoVazia(s))) return 'AFN-λ';
    if (automato['estados-iniciais'].length > 1) return 'AFN';
    // Usa uma chave por origem e símbolo para detectar destinos múltiplos.
    const chaves = new Set(automato.transicoes.map(([q, , s]) => JSON.stringify([q, s])));
    if (chaves.size !== automato.transicoes.length) return 'AFN';
    return chaves.size === automato.estados.length * automato.alfabeto.length ? 'AFD completo' : 'AFD parcial';
}

// Preserva o texto original para edição e usa o JSON validado pelo C no painel.
function modeloResposta(resposta, nome, entrada = resposta.texto) {
    return {nome, entrada, json: resposta.texto, automato: resposta.dados.automato1};
}

// Valida a entrada no núcleo antes de trocar o autômato e exibi-lo no painel.
async function carregar(letra, nome, entrada, exemplo = '') {
    const resposta = await chamarMotor({opcao: 0, a: entrada});
    estado[letra] = {...modeloResposta(resposta, nome, entrada), exemplo};
    estado.fonte = letra;
}

// Encaminha um exemplo legível ao mesmo fluxo de validação dos arquivos enviados.
async function carregarExemplo(letra, exemplo) {
    if (exemplo.erro) throw new Error(exemplo.erro);
    await carregar(letra, exemplo.nome, exemplo.conteudo, exemplo.nome);
}

// Monta os controles de catálogo, importação e edição do autômato A ou B.
function criarOperando(letra) {
    const fragmento = id('modelo-operando').content.cloneNode(true);
    const campo = fragmento.querySelector('fieldset');
    const seletor = campo.querySelector('select');
    const arquivo = campo.querySelector('input');
    const abrir = campo.querySelector('.abrir-arquivo');
    const editar = campo.querySelector('.editar-arquivo');
    const titulo = `Autômato ${letra.toUpperCase()}`;
    campo.querySelector('legend').textContent = titulo;
    seletor.id = `exemplo-${letra}`;
    campo.querySelector('label').htmlFor = seletor.id;
    seletor.setAttribute('aria-label', `Selecionar ${titulo} em entradas`);
    arquivo.setAttribute('aria-label', `Arquivo JSON do ${titulo}`);
    // Aciona o seletor de arquivos do navegador pelo botão visível.
    abrir.addEventListener('click', () => arquivo.click());
    // Resolve a escolha usando o nome do exemplo no catálogo.
    seletor.addEventListener('change', () => {
        const exemplo = exemplos.get(seletor.value);
        // Valida o exemplo e limpa o aviso quando ele é carregado.
        trabalhar(async () => {
            await carregarExemplo(letra, exemplo);
            notificar('');
        });
    });
    // Recebe o arquivo escolhido e libera o campo para a próxima seleção.
    arquivo.addEventListener('change', () => {
        const selecionado = arquivo.files[0];
        arquivo.value = '';
        if (!selecionado) return;
        // Decodifica em UTF-8 estrito antes de validar o autômato.
        trabalhar(async () => {
            const utf8 = new TextDecoder('utf-8', {fatal: true});
            await carregar(letra, selecionado.name, utf8.decode(await selecionado.arrayBuffer()));
            notificar('');
        });
    });
    // Abre o texto original e associa a edição ao autômato selecionado.
    editar.addEventListener('click', () => {
        editando = letra;
        id('titulo-editor').textContent = `Editar ${titulo}`;
        id('editor-json').value = estado[letra]?.entrada ?? baseEditor;
        id('erro-editor').hidden = true;
        editor.showModal();
    });
    operandos[letra] = {campo, seletor, abrir, editar};
    id('operandos').append(fragmento);
}

// Ajusta campos e botões às entradas disponíveis e à operação escolhida.
function atualizarControles() {
    const n = opcao();
    const ultima = Boolean(estado.resultado);
    const visivel = estado[estado.fonte];
    const apto = n === 10 ? ultima : estado.a && (!binaria(n) || estado.b);
    id('executar').disabled = estado.ocupado || !apto;
    id('executar').textContent = estado.ocupado ? 'Processando…' : n === 5 ? 'Testar palavra' : 'Executar operação';
    operacao.disabled = estado.ocupado;
    id('reutilizar').disabled = estado.ocupado || !visivel || estado.fonte === 'a';
    id('salvar').disabled = estado.ocupado || !visivel;
    id('baixar').disabled = !visivel;
    id('area-palavra').hidden = n !== 5;
    id('descricao-operacao').textContent = n === 10 && !ultima
        ? 'Gere um autômato para poder exportar o resultado.' : operacoes.get(n)[1];
    operandos.a.campo.hidden = n === 10;
    operandos.b.campo.hidden = !binaria(n);
    for (const [letra, {campo, seletor, abrir, editar}] of Object.entries(operandos)) {
        seletor.disabled = estado.ocupado || !exemplos.size;
        abrir.disabled = editar.disabled = estado.ocupado;
        seletor.value = estado[letra]?.exemplo ?? '';
        campo.querySelector('.nome-arquivo').textContent = estado[letra]?.nome ?? 'Nenhum arquivo';
        campo.querySelector('.tipo-arquivo').textContent = estado[letra] ? tipoAutomato(estado[letra].automato) : '';
    }
}

// Executa uma ação por vez e mostra falhas no aviso do painel por padrão.
async function trabalhar(funcao, erro = mensagem => notificar(mensagem, 'erro')) {
    if (estado.ocupado) return;
    estado.ocupado = true;
    atualizarControles();
    try {
        await funcao();
    } catch (falha) {
        erro(falha.message);
    } finally {
        estado.ocupado = false;
        atualizarControles();
        atualizarPainel();
    }
}

// Envia a operação e atualiza o veredito ou o autômato resultante.
async function executar() {
    const n = opcao();
    // A opção 10 usa o último resultado, independentemente do autômato exibido.
    const dados = {opcao: n, a: (n === 10 ? estado.resultado : estado.a).entrada};
    if (binaria(n)) dados.b = estado.b.entrada;
    if (n === 5) Object.assign(dados, {formato: formato.value, palavra: id('palavra').value});
    const resposta = await chamarMotor(dados);
    if (n === 5) {
        estado.fonte = 'a';
        notificar(resposta.dados.aceita ? 'Palavra aceita' : 'Palavra rejeitada', resposta.dados.aceita ? '' : 'rejeitada');
        return;
    }
    const titulo = n === 10 ? estado.resultado.nome : operacoes.get(n)[0];
    estado.resultado = modeloResposta(resposta, titulo);
    estado.fonte = 'resultado';
    notificar(n === 10 ? 'JSON pronto para salvar em saidas/ ou baixar.' : '');
    if (n === 10) estado.visao = 'json';
}

// Desenha a fonte exibida e mostra o aviso quando ela ultrapassa 48 estados.
function desenharPainel() {
    const modelo = estado[estado.fonte];
    const largura = id('diagrama').clientWidth;
    if (!modelo || estado.visao !== 'diagrama' || !largura) return;
    const grande = modelo.automato.estados.length > 48;
    id('grafico').hidden = grande;
    id('legenda').hidden = grande;
    id('aviso-diagrama').hidden = !grande;
    if (grande) id('aviso-diagrama').textContent = 'Este autômato tem mais de 48 estados. Use Transições ou JSON para inspecioná-lo.';
    else {
        const grafico = id('grafico');
        grafico.setAttribute('aria-label', `Diagrama de ${fontes[estado.fonte]} · ${modelo.nome}`);
        desenhar(grafico, modelo.automato, largura);
    }
}

// Lista estados iniciais e finais e apresenta as transições em linhas.
function preencherTabela(a) {
    // Usa um rótulo de ausência quando uma lista está vazia.
    const nomes = lista => lista.join(', ') || 'nenhum';
    id('lista-estados').textContent = `Iniciais · ${nomes(a['estados-iniciais'])}  |  Finais · ${nomes(a['estados-finais'])}`;
    const linhas = document.createDocumentFragment();
    for (const [origem, destino, s] of a.transicoes) {
        const linha = document.createElement('tr');
        for (const valor of [origem, rotuloSimbolo(s), destino]) linha.insertCell().textContent = valor;
        linhas.append(linha);
    }
    if (!a.transicoes.length) {
        const linha = document.createElement('tr');
        const celula = linha.insertCell();
        celula.colSpan = 3;
        celula.textContent = 'Nenhuma transição.';
        linhas.append(linha);
    }
    id('lista-transicoes').replaceChildren(linhas);
}

// Sincroniza o título, as contagens e a aba visível com a fonte selecionada.
function atualizarPainel() {
    // Inclui no seletor apenas fontes com um autômato disponível.
    const origens = Object.entries(fontes).filter(([chave]) => estado[chave]);
    const seletor = id('origem-visual');
    // Cada opção guarda a chave do autômato que será exibido.
    seletor.replaceChildren(...origens.map(([chave, titulo]) => new Option(titulo, chave)));
    if (!estado[estado.fonte] && origens.length) estado.fonte = origens[0][0];
    seletor.value = estado.fonte;
    const modelo = estado[estado.fonte];
    id('painel-visual').hidden = !modelo;
    if (!modelo) return;
    const a = modelo.automato;
    id('titulo-resultado').textContent = fontes[estado.fonte];
    id('resumo-resultado').textContent = `${modelo.nome} · ${tipoAutomato(a)}`;
    id('total-estados').textContent = a.estados.length;
    id('total-transicoes').textContent = a.transicoes.length;
    id('total-simbolos').textContent = a.alfabeto.length;
    id('total-finais').textContent = a['estados-finais'].length;
    for (const botao of id('abas').querySelectorAll('button'))
        botao.setAttribute('aria-pressed', String(botao.dataset.visao === estado.visao));
    for (const painel of document.querySelectorAll('[data-painel]')) painel.hidden = painel.dataset.painel !== estado.visao;
    if (estado.visao === 'diagrama') desenharPainel();
    else if (estado.visao === 'transicoes') preencherTabela(a);
    else id('json-atual').textContent = modelo.json;
}

// Orienta a digitação conforme o uso de texto ou de uma lista de símbolos.
function atualizarFormato() {
    const simbolos = formato.value === 'simbolos';
    id('palavra').placeholder = simbolos ? '["a b", " "]' : 'Ex. abb ou ab ab';
    id('ajuda-palavra').textContent = simbolos ? 'Informe um item por símbolo. Use [] para testar a palavra vazia.'
        : 'Deixe em branco para testar ε. Para escolher símbolos exatos, use a lista JSON.';
}

criarOperando('a');
criarOperando('b');
atualizarFormato();
// Limpa o aviso anterior e atualiza os campos ao trocar de operação.
operacao.addEventListener('change', () => {
    notificar('');
    atualizarControles();
});
formato.addEventListener('change', atualizarFormato);
// Executa a operação na página ao enviar o formulário.
id('formulario-operacao').addEventListener('submit', evento => {
    evento.preventDefault();
    if (!id('executar').disabled) trabalhar(executar);
});
// Mostra a referência do formato JSON.
id('abrir-ajuda').addEventListener('click', () => id('dialogo-ajuda').showModal());
// Fecha o editor ao cancelar a edição.
id('cancelar-json').addEventListener('click', () => editor.close());
// Recebe o texto editado e bloqueia o botão Aplicar durante a validação.
id('formulario-json').addEventListener('submit', evento => {
    evento.preventDefault();
    id('erro-editor').hidden = true;
    id('aplicar-json').disabled = true;
    // Atualiza a entrada e fecha o editor após a validação bem-sucedida.
    trabalhar(async () => {
        await carregar(editando, 'editado.json', id('editor-json').value);
        notificar('');
        editor.close();
    }, mensagem => {
        // Mantém o erro dentro do editor para facilitar a correção.
        id('erro-editor').hidden = false;
        id('erro-editor').textContent = mensagem;
    }).finally(() => {
        // Permite usar Aplicar novamente assim que a validação termina.
        id('aplicar-json').disabled = false;
    });
});
// Alterna o painel entre os autômatos de entrada e o resultado.
id('origem-visual').addEventListener('change', evento => {
    estado.fonte = evento.target.value;
    atualizarControles();
    atualizarPainel();
});
// Troca entre diagrama, tabela e JSON para o autômato selecionado.
id('abas').addEventListener('click', evento => {
    if (!evento.target.dataset.visao) return;
    estado.visao = evento.target.dataset.visao;
    atualizarPainel();
});
// Reaproveita o autômato exibido como a entrada A.
id('reutilizar').addEventListener('click', () => {
    const modelo = estado[estado.fonte];
    const nome = estado.fonte === 'resultado' ? 'resultado.json' : modelo.nome;
    estado.a = {...modelo, nome, exemplo: modelo.exemplo ?? ''};
    estado.fonte = 'a';
    if (opcao() === 10) operacao.value = '3';
    atualizarControles();
    atualizarPainel();
    notificar('Autômato exibido carregado em A.');
});
// Abre o diálogo de gravação com um nome sugerido para a fonte exibida.
id('salvar').addEventListener('click', () => {
    const modelo = estado[estado.fonte];
    const nome = id('nome-saida');
    nome.value = estado.fonte === 'resultado' ? 'resultado-lfa.json' : modelo.nome;
    id('erro-saida').hidden = true;
    dialogoSaida.showModal();
    nome.select();
});
// Cancela a escolha do nome.
id('cancelar-saida').addEventListener('click', () => dialogoSaida.close());
// Envia o JSON exibido para gravar na pasta do projeto.
id('formulario-saida').addEventListener('submit', evento => {
    evento.preventDefault();
    if (estado.ocupado) return;
    const pedido = {nome: id('nome-saida').value, a: estado[estado.fonte].json};
    id('erro-saida').hidden = true;
    id('confirmar-saida').disabled = true;
    // Confirma a substituição apenas quando o gravador aponta um conflito.
    trabalhar(async () => {
        let resposta;
        try {
            resposta = await chamarMotor(pedido, './api/salvar');
        } catch (falha) {
            if (falha.status !== 409) throw falha;
            if (!dialogoSaida.open || !window.confirm('Arquivo existente. Substituir?')) return;
            resposta = await chamarMotor({...pedido, substituir: true}, './api/salvar');
        }
        dialogoSaida.close();
        notificar(`Salvo em ${resposta.dados.caminho}.`);
    }, mensagem => {
        // Exibe a falha no diálogo para permitir corrigir o nome.
        const aviso = id('erro-saida');
        aviso.textContent = mensagem;
        aviso.hidden = false;
    }).finally(() => {
        // Libera o botão para a próxima tentativa de gravação.
        id('confirmar-saida').disabled = false;
    });
});
// Baixa o JSON validado do autômato que aparece no painel.
id('baixar').addEventListener('click', () => {
    const modelo = estado[estado.fonte];
    const url = URL.createObjectURL(new Blob([modelo.json], {type: 'application/json'}));
    const link = document.createElement('a');
    link.href = url;
    link.download = estado.fonte === 'resultado' ? 'resultado-lfa.json' : modelo.nome;
    link.click();
    // Libera a URL temporária depois de dar início ao download.
    setTimeout(() => URL.revokeObjectURL(url), 1000);
});
new ResizeObserver(desenharPainel).observe(id('diagrama'));

// Carrega o catálogo inicial e abre um exemplo em A quando disponível.
trabalhar(async () => {
    const {dados} = await respostaJSON('./api/exemplos');
    // Indexa os exemplos pelo nome que o seletor usa.
    exemplos = new Map(dados.map(exemplo => [exemplo.nome, exemplo]));
    for (const {seletor} of Object.values(operandos)) {
        seletor.replaceChildren(new Option('Escolher arquivo', ''));
        seletor.options[0].disabled = true;
        for (const {nome, titulo} of exemplos.values()) seletor.add(new Option(titulo, nome));
    }
    // Se o exemplo de AFN com λ estiver ausente, escolhe o primeiro legível.
    const inicial = exemplos.get('ramificacoes_lambda.json') ?? dados.find(exemplo => !exemplo.erro);
    if (inicial) await carregarExemplo('a', inicial);
});
